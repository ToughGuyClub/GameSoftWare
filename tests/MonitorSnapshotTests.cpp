#include "MonitorSnapshot.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <locale>

namespace
{
    class CommaDecimal : public std::numpunct<char>
    {
        char do_decimal_point() const override
        {
            return ',';
        }
    };
}

int main()
{
    Monitoring::Snapshot snapshot;
    snapshot.instanceId = "serializer-test";
    snapshot.playerPosition = {1.25f, -2.5f};
    snapshot.frame.fps = std::numeric_limits<double>::infinity();
    Monitoring::Npc npc;
    npc.id = "18446744073709551615";
    npc.health = 42;
    npc.maxHealth = 60;
    npc.name = "한글 \"이름\"\\\n\t";
    npc.name.push_back('\1');
    snapshot.npcs.push_back(npc);
    Monitoring::Memory memory;
    memory.subjectId = "42";
    memory.informantName = "연락원";
    memory.position = {7, 8};
    memory.visible = false;
    snapshot.npcs[0].memories.push_back(memory);
    Monitoring::Village village;
    village.id = "village-0";
    village.moodScore = 42;
    village.moodLabel = "불안";
    snapshot.villages.push_back(village);
    const auto previous = std::locale();
    std::locale::global(std::locale(std::locale::classic(), new CommaDecimal));
    const auto json = Monitoring::Serialize(snapshot);
    std::locale::global(previous);
    assert(json.find("\"schemaVersion\":1") != std::string::npos);
    assert(json.find("\"id\":\"18446744073709551615\"") != std::string::npos);
    assert(json.find("한글 \\\"이름\\\"\\\\\\u000a\\u0009\\u0001") != std::string::npos);
    assert(json.find("\"x\":1.25,\"y\":-2.5") != std::string::npos);
    assert(json.find("\"fps\":null") != std::string::npos);
    assert(json.find("\"health\":42,\"maxHealth\":60") != std::string::npos);
    assert(json.find("\"npcHealth\":true") != std::string::npos);
    assert(json.find("\"completedContracts\":0") != std::string::npos);
    assert(json.find("\"saveSucceeded\":true") != std::string::npos);
    assert(json.find("\"informantName\":\"연락원\"") != std::string::npos);
    assert(json.find("\"visible\":false") != std::string::npos);
    assert(json.find("\"mood\":{\"score\":42,\"label\":\"불안\"}") != std::string::npos);
    std::cout << json << '\n';
}
