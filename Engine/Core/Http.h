#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct HttpResponse {
    int status = 0;
    std::vector<uint8_t> body;
    std::string error;

    std::string bodyText() const { return std::string(body.begin(), body.end()); }
};

HttpResponse httpRequest(const std::string& method, const std::string& url,
                         const std::vector<uint8_t>& body = {}, const std::string& contentType = {});

std::string urlEncode(const std::string& text);
