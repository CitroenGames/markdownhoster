#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <regex>

#include <cmark.h>

#if _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET socket_t;
#pragma comment(lib, "Ws2_32.lib")
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET -1
#define SOCKET_ERROR   -1
#endif

static const int PORT = 80;

std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string httpResp(const std::string& body,
    const std::string& status = "200 OK",
    const std::string& type = "text/html; charset=utf-8")
{
    std::ostringstream o;
    o << "HTTP/1.1 " << status << "\r\n";
    o << "Content-Type: " << type << "\r\n";
    o << "Content-Length: " << body.size() << "\r\n";
    o << "Connection: close\r\n\r\n";
    o << body;
    return o.str();
}

std::string fixMarkdownLinks(const std::string& html) {
    // Replace .md links with no extension (server will handle routing)
    std::regex mdLink("href=\"([^\"]*\\.md)\"");
    return std::regex_replace(html, mdLink, "href=\"$1\"");
}

std::string autoLinkify(const std::string& html) {
    // Convert bare URLs to clickable links
    std::regex urlPattern("(https?://[^\\s<>\"]+)");
    return std::regex_replace(html, urlPattern, "<a href=\"$1\">$1</a>");
}

void handle(socket_t client) {
    char buf[4096];
    int r = recv(client, buf, sizeof(buf) - 1, 0);
    if (r <= 0) {
#if _WIN32
        closesocket(client);
#else
        close(client);
#endif
        return;
    }
    buf[r] = 0;

    std::string method, path, proto;
    std::istringstream ss(buf);
    ss >> method >> path >> proto;

    if (method != "GET") {
        auto resp = httpResp("<h1>405</h1>", "405 Method Not Allowed");
        send(client, resp.c_str(), resp.size(), 0);
#if _WIN32
        closesocket(client);
#else
        close(client);
#endif
        return;
    }

    if (path == "/") path = "/index.md";
    if (path[0] == '/') path.erase(0, 1);

    if (path.find("..") != std::string::npos) {
        auto resp = httpResp("<h1>400</h1>", "400 Bad Request");
        send(client, resp.c_str(), resp.size(), 0);
#if _WIN32
        closesocket(client);
#else
        close(client);
#endif
        return;
    }

    std::string md = readFile(path);
    if (md.empty()) {
        auto resp = httpResp("<h1>404</h1>", "404 Not Found");
        send(client, resp.c_str(), resp.size(), 0);
#if _WIN32
        closesocket(client);
#else
        close(client);
#endif
        return;
    }

    // real markdown -> html
    char* html = cmark_markdown_to_html(md.c_str(), md.size(), CMARK_OPT_DEFAULT);

    std::string htmlStr = autoLinkify(std::string(html));
    htmlStr = fixMarkdownLinks(htmlStr);
    free(html);

    std::string final =
        "<!doctype html><html><head>"
        "<meta charset='utf-8'>"
        "<style>"
        "body{max-width:850px;margin:40px auto;font-family:system-ui;line-height:1.6;padding:0 20px;} "
        "pre{background:#f6f8fa;padding:12px;border-radius:6px;overflow:auto;} "
        "code{background:#eee;padding:3px 5px;border-radius:4px;} "
        "a{color:#0969da;text-decoration:none;} "
        "a:hover{text-decoration:underline;}"
        "</style>"
        "</head><body>"
        + htmlStr +
        "</body></html>";

    std::string resp = httpResp(final);
    send(client, resp.c_str(), resp.size(), 0);

#if _WIN32
    closesocket(client);
#else
    close(client);
#endif
}

int main() {
#if _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif

    socket_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return 1;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    bind(s, (sockaddr*)&addr, sizeof(addr));
    listen(s, 5);

    std::cout << "Listening on http://localhost:" << PORT << "\n";

    while (true) {
        sockaddr_in clientAddr{};
        socklen_t len = sizeof(clientAddr);

        socket_t c = accept(s, (sockaddr*)&clientAddr, &len);
        if (c == INVALID_SOCKET) continue;

        std::thread(handle, c).detach();
    }

#if _WIN32
    WSACleanup();
#endif
}