#include "Http.h"

#include <cctype>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

namespace {

constexpr int TimeoutMs = 15000;

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

std::string describeError(DWORD code) {
    switch (code) {
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: return "server not found";
    case ERROR_WINHTTP_CANNOT_CONNECT: return "could not connect";
    case ERROR_WINHTTP_TIMEOUT: return "timed out";
    case ERROR_WINHTTP_SECURE_FAILURE: return "secure connection failed";
    case ERROR_WINHTTP_CONNECTION_ERROR: return "connection lost";
    case ERROR_WINHTTP_UNRECOGNIZED_SCHEME: return "address must start with http:// or https://";
    case ERROR_WINHTTP_INVALID_URL: return "invalid address";
    default: return "network error " + std::to_string(code);
    }
}

struct Handle {
    HINTERNET h = nullptr;
    ~Handle() { if (h) WinHttpCloseHandle(h); }
};

}

HttpResponse httpRequest(const std::string& method, const std::string& url,
                         const std::vector<uint8_t>& body, const std::string& contentType) {
    HttpResponse response;
    auto fail = [&] {
        response.error = describeError(GetLastError());
        return response;
    };

    std::wstring wideUrl = widen(url);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = (DWORD)-1;
    parts.dwUrlPathLength = (DWORD)-1;
    parts.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &parts)) return fail();
    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) +
                        std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty()) path = L"/";

    Handle session{ WinHttpOpen(L"Ulvesteen", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0) };
    if (!session.h) return fail();
    WinHttpSetTimeouts(session.h, TimeoutMs, TimeoutMs, TimeoutMs, TimeoutMs);

    Handle connection{ WinHttpConnect(session.h, host.c_str(), parts.nPort, 0) };
    if (!connection.h) return fail();

    DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    Handle request{ WinHttpOpenRequest(connection.h, widen(method).c_str(), path.c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags) };
    if (!request.h) return fail();

    std::wstring headers = contentType.empty() ? L"" : L"Content-Type: " + widen(contentType) + L"\r\n";
    void* data = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<uint8_t*>(body.data());
    if (!WinHttpSendRequest(request.h, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(), (DWORD)-1L,
                            data, (DWORD)body.size(), (DWORD)body.size(), 0))
        return fail();
    if (!WinHttpReceiveResponse(request.h, nullptr)) return fail();

    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
        return fail();
    response.status = (int)status;

    while (true) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.h, &available)) return fail();
        if (available == 0) break;
        size_t offset = response.body.size();
        response.body.resize(offset + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.h, response.body.data() + offset, available, &read)) return fail();
        response.body.resize(offset + read);
    }
    return response;
}

#else
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using Socket = int;
static const Socket BadSocket = -1;
static void closeSocket(Socket s) { close(s); }

namespace {

constexpr int TimeoutSeconds = 15;

#ifdef MSG_NOSIGNAL
constexpr int SendFlags = MSG_NOSIGNAL;
#else
constexpr int SendFlags = 0;
#endif

void setTimeouts(Socket s) {
    timeval tv{ TimeoutSeconds, 0 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
}

bool sendAll(Socket s, const char* data, size_t size) {
    while (size > 0) {
        int chunk = static_cast<int>(size > 65536 ? 65536 : size);
        int sent = send(s, data, chunk, SendFlags);
        if (sent <= 0) return false;
        data += sent;
        size -= sent;
    }
    return true;
}

Socket connectTo(const std::string& host, const std::string& port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* results = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &results) != 0)
        return BadSocket;

    Socket s = BadSocket;
    for (addrinfo* a = results; a; a = a->ai_next) {
        s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (s == BadSocket) continue;
        setTimeouts(s);
        if (connect(s, a->ai_addr, static_cast<int>(a->ai_addrlen)) == 0) break;
        closeSocket(s);
        s = BadSocket;
    }
    freeaddrinfo(results);
    return s;
}

bool dechunk(const std::string& raw, size_t pos, std::vector<uint8_t>& out) {
    while (true) {
        size_t lineEnd = raw.find("\r\n", pos);
        if (lineEnd == std::string::npos) return false;
        size_t size = std::strtoul(raw.substr(pos, lineEnd - pos).c_str(), nullptr, 16);
        pos = lineEnd + 2;
        if (size == 0) return true;
        if (pos + size > raw.size()) return false;
        out.insert(out.end(), raw.begin() + pos, raw.begin() + pos + size);
        pos += size + 2;
    }
}

}

HttpResponse httpRequest(const std::string& method, const std::string& url,
                         const std::vector<uint8_t>& body, const std::string& contentType) {
    HttpResponse response;

    const std::string scheme = "http://";
    if (url.compare(0, scheme.size(), scheme) != 0) {
        response.error = "only http:// addresses are supported on this platform";
        return response;
    }
    std::string rest = url.substr(scheme.size());
    size_t slash = rest.find('/');
    std::string hostPort = rest.substr(0, slash);
    std::string path = slash == std::string::npos ? "/" : rest.substr(slash);
    std::string host = hostPort, port = "80";
    if (size_t colon = hostPort.find(':'); colon != std::string::npos) {
        host = hostPort.substr(0, colon);
        port = hostPort.substr(colon + 1);
    }
    if (host.empty()) {
        response.error = "address has no host";
        return response;
    }

    Socket s = connectTo(host, port);
    if (s == BadSocket) {
        response.error = "could not connect to " + hostPort;
        return response;
    }

    std::string head = method + " " + path + " HTTP/1.1\r\n"
        "Host: " + hostPort + "\r\n"
        "User-Agent: Ulvesteen\r\n"
        "Connection: close\r\n"
        "Content-Length: " + std::to_string(body.size()) + "\r\n";
    if (!contentType.empty())
        head += "Content-Type: " + contentType + "\r\n";
    head += "\r\n";

    if (!sendAll(s, head.data(), head.size()) ||
        !sendAll(s, reinterpret_cast<const char*>(body.data()), body.size())) {
        closeSocket(s);
        response.error = "connection lost while sending";
        return response;
    }

    std::string raw;
    char buffer[65536];
    while (true) {
        int got = recv(s, buffer, sizeof(buffer), 0);
        if (got < 0) {
            closeSocket(s);
            response.error = "connection lost while receiving";
            return response;
        }
        if (got == 0) break;
        raw.append(buffer, got);
    }
    closeSocket(s);

    size_t headerEnd = raw.find("\r\n\r\n");
    size_t space = raw.find(' ');
    if (headerEnd == std::string::npos || space == std::string::npos || space > headerEnd) {
        response.error = "server sent a malformed response";
        return response;
    }
    response.status = std::atoi(raw.c_str() + space + 1);

    std::string headers = raw.substr(0, headerEnd);
    for (char& c : headers) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t bodyStart = headerEnd + 4;
    if (headers.find("transfer-encoding: chunked") != std::string::npos) {
        if (!dechunk(raw, bodyStart, response.body))
            response.error = "server sent a malformed response";
    } else {
        response.body.assign(raw.begin() + bodyStart, raw.end());
    }
    return response;
}

#endif

std::string urlEncode(const std::string& text) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}
