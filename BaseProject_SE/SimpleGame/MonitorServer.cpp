#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include "MonitorServer.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <iostream>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr size_t MaxClients = 8;
    constexpr size_t MaxRequestBytes = 8192;

    bool NonBlocking(SOCKET socket)
    {
        u_long enabled = 1;
        return ioctlsocket(socket, FIONBIO, &enabled) == 0;
    }

    bool ReadAsset(const wchar_t* name, std::string& contents)
    {
        wchar_t module[32768]{};
        DWORD length = GetModuleFileNameW(nullptr, module, 32768);
        if (!length || length >= 32768)
        {
            return false;
        }
        std::wstring path(module, length);
        path = path.substr(0, path.find_last_of(L"\\/")) + L"\\Monitor\\" + name;
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            return false;
        }
        LARGE_INTEGER size{};
        bool ok = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 2 * 1024 * 1024;
        if (ok)
        {
            contents.resize(static_cast<size_t>(size.QuadPart));
            DWORD bytes = 0;
            ok = ReadFile(file, &contents[0], static_cast<DWORD>(contents.size()), &bytes, nullptr) &&
                 bytes == contents.size();
        }
        CloseHandle(file);
        return ok;
    }

    std::string Response(const char* status, const char* contentType, const std::string& body)
    {
        return std::string("HTTP/1.1 ") + status + "\r\nContent-Type: " + contentType +
               "\r\nContent-Length: " + std::to_string(body.size()) +
               "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff"
               "\r\nContent-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'"
               "\r\nReferrer-Policy: no-referrer\r\n\r\n" +
               body;
    }

    std::string Lower(std::string value)
    {
        for (char& c : value)
        {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return value;
    }

    std::string Trim(std::string value)
    {
        const size_t first = value.find_first_not_of(" \t");
        if (first == std::string::npos)
        {
            return {};
        }
        return value.substr(first, value.find_last_not_of(" \t") - first + 1);
    }
}

struct MonitorServer::State
{
    struct Asset
    {
        std::string body;
        const char* contentType;
    };
    struct Client
    {
        SOCKET socket;
        std::string request, response;
        size_t sent = 0;
        Clock::time_point deadline = Clock::now() + std::chrono::seconds(2);
    };
    SOCKET listener = INVALID_SOCKET;
    unsigned short port = 0;
    bool winsock = false;
    std::atomic<bool> running{false}, stopping{false};
    std::thread worker;
    std::mutex mutex;
    std::string snapshot, instanceId;
    std::map<std::string, Asset> assets;

    std::string Respond(const std::string& request)
    {
        size_t end = request.find("\r\n");
        std::string line = request.substr(0, end);
        size_t space = line.find(' ', 4);
        if (line.compare(0, 4, "GET ") != 0)
        {
            return Response("405 Method Not Allowed", "text/plain; charset=utf-8", "읽기 전용 모니터입니다.");
        }
        if (space == std::string::npos || line.substr(space + 1) != "HTTP/1.1")
        {
            return Response("400 Bad Request", "text/plain", "Invalid request");
        }
        std::string host, origin;
        bool duplicateHost = false;
        size_t cursor = end + 2;
        while ((end = request.find("\r\n", cursor)) != std::string::npos && end > cursor)
        {
            std::string header = request.substr(cursor, end - cursor);
            size_t colon = header.find(':');
            if (colon == std::string::npos)
            {
                return Response("400 Bad Request", "text/plain", "Invalid header");
            }
            std::string key = Lower(header.substr(0, colon));
            std::string value = Trim(header.substr(colon + 1));
            if (key == "host")
            {
                duplicateHost = !host.empty();
                host = Lower(value);
            }
            if (key == "origin")
            {
                origin = Lower(value);
            }
            cursor = end + 2;
        }
        const std::string loopback = "127.0.0.1:" + std::to_string(port);
        const std::string localhost = "localhost:" + std::to_string(port);
        // 로컬 리스너라도 임의의 웹 사이트가 붙지 않도록 Host와 Origin을 확인한다.
        if (duplicateHost || (host != loopback && host != localhost) || (!origin.empty() && origin != "http://" + host))
        {
            return Response("403 Forbidden", "text/plain", "Local monitor origin required");
        }
        std::string path = line.substr(4, space - 4);
        if (path == "/api/v1/snapshot")
        {
            std::string copy;
            {
                std::lock_guard<std::mutex> lock(mutex);
                copy = snapshot;
            }
            return copy.empty()
                       ? Response("503 Service Unavailable", "application/json", "{\"error\":\"waiting_for_snapshot\"}")
                       : Response("200 OK", "application/json; charset=utf-8", copy);
        }
        auto asset = assets.find(path);
        if (asset != assets.end())
        {
            return Response("200 OK", asset->second.contentType, asset->second.body);
        }
        return Response("404 Not Found", "text/plain", "Not found");
    }

    void Run()
    {
        std::vector<Client> clients;
        try
        {
            while (!stopping)
            {
                fd_set reads, writes;
                FD_ZERO(&reads);
                FD_ZERO(&writes);
                FD_SET(listener, &reads);
                for (const auto& client : clients)
                {
                    if (client.response.empty())
                    {
                        FD_SET(client.socket, &reads);
                    }
                    else
                    {
                        FD_SET(client.socket, &writes);
                    }
                }
                timeval timeout{0, 100000};
                if (select(0, &reads, &writes, nullptr, &timeout) == SOCKET_ERROR)
                {
                    break;
                }
                // 기존 연결부터 처리한다. 다음 select에서 새 연결을 검사한다.
                for (size_t i = clients.size(); i > 0; --i)
                {
                    Client& client = clients[i - 1];
                    bool remove = Clock::now() >= client.deadline;
                    if (!remove && FD_ISSET(client.socket, &reads))
                    {
                        char buffer[2048];
                        int received = recv(client.socket, buffer, sizeof(buffer), 0);
                        if (received > 0)
                        {
                            client.request.append(buffer, received);
                            if (client.request.size() > MaxRequestBytes)
                            {
                                remove = true;
                            }
                            else if (client.request.find("\r\n\r\n") != std::string::npos)
                            {
                                client.response = Respond(client.request);
                                client.deadline = Clock::now() + std::chrono::seconds(2);
                            }
                        }
                        else
                        {
                            remove = received == 0 || WSAGetLastError() != WSAEWOULDBLOCK;
                        }
                    }
                    if (!remove && FD_ISSET(client.socket, &writes))
                    {
                        int bytes = static_cast<int>((std::min)(client.response.size() - client.sent, size_t(16384)));
                        int sent = send(client.socket, client.response.data() + client.sent, bytes, 0);
                        if (sent > 0)
                        {
                            client.sent += sent;
                            remove = client.sent == client.response.size();
                        }
                        else
                        {
                            remove = sent == 0 || WSAGetLastError() != WSAEWOULDBLOCK;
                        }
                    }
                    if (remove)
                    {
                        closesocket(client.socket);
                        clients.erase(clients.begin() + i - 1);
                    }
                }
                if (FD_ISSET(listener, &reads))
                {
                    SOCKET socket = accept(listener, nullptr, nullptr);
                    if (socket != INVALID_SOCKET)
                    {
                        if (clients.size() >= MaxClients || !NonBlocking(socket))
                        {
                            closesocket(socket);
                        }
                        else
                        {
                            clients.push_back({socket});
                        }
                    }
                }
            }
        }
        catch (const std::exception& error)
        {
            std::cerr << "모니터 서버 오류: " << error.what() << '\n';
        }
        for (const auto& client : clients)
        {
            closesocket(client.socket);
        }
        running = false;
    }
};

MonitorServer::MonitorServer() : state(new State)
{
}

MonitorServer::~MonitorServer()
{
    Stop();
}

bool MonitorServer::Start()
{
    Stop();
    state->assets = {{"/", {"", "text/html; charset=utf-8"}},
                     {"/monitor.css", {"", "text/css; charset=utf-8"}},
                     {"/monitor.js", {"", "text/javascript; charset=utf-8"}}};
    if (!ReadAsset(L"index.html", state->assets["/"].body) ||
        !ReadAsset(L"monitor.css", state->assets["/monitor.css"].body) ||
        !ReadAsset(L"monitor.js", state->assets["/monitor.js"].body))
    {
        std::cerr << "모니터 시작 실패: 실행 파일 옆 Monitor 폴더의 HTML/CSS/JS 파일을 확인하세요.\n";
        return false;
    }
    GUID guid{};
    wchar_t guidText[40]{};
    if (FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, guidText, 40))
    {
        std::cerr << "모니터 실행 ID 생성 실패\n";
        return false;
    }
    std::wstring wideId(guidText);
    state->instanceId.assign(wideId.begin(), wideId.end());
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
    {
        std::cerr << "모니터 소켓 초기화 실패\n";
        return false;
    }
    state->winsock = true;
    for (unsigned short port = 18765; port < 18775; ++port)
    {
        SOCKET candidate = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (candidate == INVALID_SOCKET)
        {
            break;
        }
        BOOL exclusive = TRUE;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(port);
        if (setsockopt(candidate, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
                       sizeof(exclusive)) == 0 &&
            bind(candidate, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 &&
            listen(candidate, SOMAXCONN) == 0 && NonBlocking(candidate))
        {
            state->listener = candidate;
            state->port = port;
            break;
        }
        closesocket(candidate);
    }
    if (state->listener == INVALID_SOCKET)
    {
        std::cerr << "모니터 시작 실패: 로컬 포트 18765~18774를 사용할 수 없습니다.\n";
        Stop();
        return false;
    }
    state->snapshot.clear();
    state->stopping = false;
    state->running = true;
    try
    {
        state->worker = std::thread(
            [this]()
            {
                state->Run();
            });
    }
    catch (const std::exception& error)
    {
        std::cerr << "모니터 스레드 시작 실패: " << error.what() << '\n';
        Stop();
        return false;
    }
    std::cout << "모니터: " << Url() << " · F8 별도 창 열기 · F9 백그라운드 진행 전환\n";
    return true;
}

void MonitorServer::Stop()
{
    state->stopping = true;
    if (state->worker.joinable())
    {
        state->worker.join();
    }
    if (state->listener != INVALID_SOCKET)
    {
        closesocket(state->listener);
        state->listener = INVALID_SOCKET;
    }
    if (state->winsock)
    {
        WSACleanup();
        state->winsock = false;
    }
    state->running = false;
}

bool MonitorServer::Running() const
{
    return state->running;
}

void MonitorServer::Publish(std::string json)
{
    std::lock_guard<std::mutex> lock(state->mutex);
    state->snapshot.swap(json);
}

std::string MonitorServer::Url() const
{
    return "http://127.0.0.1:" + std::to_string(state->port) + "/";
}

const std::string& MonitorServer::InstanceId() const
{
    return state->instanceId;
}

bool MonitorServer::OpenBrowser() const
{
    if (!Running())
    {
        return false;
    }
    std::string url = Url();
    std::wstring wideUrl(url.begin(), url.end());
    std::wstring parameters = L"--new-window " + wideUrl;
    // Windows에 설치된 브라우저에 새 창을 요청한다. 없으면 기본 브라우저로 연다.
    for (const wchar_t* browser : {L"msedge.exe", L"chrome.exe"})
    {
        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = SEE_MASK_FLAG_NO_UI;
        info.lpVerb = L"open";
        info.lpFile = browser;
        info.lpParameters = parameters.c_str();
        info.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&info))
        {
            return true;
        }
    }
    return reinterpret_cast<INT_PTR>(
               ShellExecuteW(nullptr, L"open", wideUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
