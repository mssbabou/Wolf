import type { Metadata } from "next";
import "./globals.css";

export const metadata: Metadata = {
  title: "Ulvesteen maps",
  description: "Maps til Ulvesteen",
};

export default function RootLayout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="da">
      <body>{children}</body>
    </html>
  );
}
