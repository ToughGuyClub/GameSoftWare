#pragma once
#include <memory>
#include <string>

// 게임 스레드는 완성된 JSON만 전달한다. 서버 스레드는 Actor와 OpenGL에 접근하지 않는다.
class MonitorServer
{
public:
    MonitorServer();
    ~MonitorServer();
    MonitorServer(const MonitorServer&) = delete;
    MonitorServer& operator=(const MonitorServer&) = delete;
    bool Start();
    void Stop();
    bool Running() const;
    void Publish(std::string json);
    bool OpenBrowser() const;
    std::string Url() const;
    const std::string& InstanceId() const;

private:
    struct State;
    std::unique_ptr<State> state;
};
