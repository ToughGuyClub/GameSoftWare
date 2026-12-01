#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 전송 방식이나 게임 Actor에 의존하지 않는 관찰용 데이터 계약이다.
namespace Monitoring
{
    struct Position
    {
        float x = 0, y = 0;
    };

    struct Memory
    {
        std::string subjectId, witnessId, informantId, name, informantName, kind;
        Position position;
        float ageSeconds = 0, confidence = 0;
        unsigned int hops = 0;
        bool visible = false, alive = true;
    };

    struct Npc
    {
        std::string id, name, role, roleLabel, activity, activityLabel, homeVillageId, currentVillageId;
        Position position, destination;
        bool active = false, moving = false;
        float sightRadius = 0;
        float health = 0, maxHealth = 0;
        int visibleCharacters = 0, knownThreats = 0;
        int ammunition = 0, defeatedMonsters = 0, cargo = 0, deliveries = 0, helpRequests = 0;
        std::string supportVillageId, lastExchange;
        std::vector<Memory> memories;
    };

    struct Monster
    {
        std::string id, activity, currentVillageId;
        Position position;
        float health = 0, maxHealth = 0;
    };

    struct Village
    {
        std::string id, name, administratorId, administratorName, status, moodLabel;
        Position center;
        float extent = 0, watchRadius = 0;
        int residents = 0, present = 0, visitors = 0, away = 0, inactive = 0;
        int monstersInside = 0, monstersNearby = 0, alertedResidents = 0;
        bool administratorActive = false, administratorPresent = false;
        int supplies = 0, receivedSupplies = 0, sentSupplies = 0, supportingGuards = 0;
        int moodScore = 100;
        bool discovered = false;
        int playerReputation = 0, questStage = 0, questKills = 0;
        std::string questObjective;
    };

    struct Frame
    {
        double fps = 0, milliseconds = 0;
        std::uint64_t drawCalls = 0, worldDrawCalls = 0, uiDrawCalls = 0, postDrawCalls = 0;
        bool focused = true, backgroundSimulation = false;
    };

    struct Snapshot
    {
        std::string worldId = "refuge-seven", worldName = "제1구역 · 폐허 마을", instanceId, simulationState;
        std::uint64_t sequence = 0, worldRevision = 0, capturedAtUnixMs = 0;
        std::uint32_t seed = 0;
        float worldTime = 0, mapHalfExtent = 0;
        int mapSide = 0, monsterCapacity = 0, kills = 0, npcsOutside = 0, monstersOutside = 0;
        std::uint64_t actors = 0, submitted = 0, culledBranches = 0;
        Frame frame;
        std::string playerId;
        Position playerPosition;
        float playerHealth = 0, playerMaxHealth = 0;
        int playerLevel = 1, playerExperience = 0, playerPoints = 0;
        int playerMedicine = 0, playerScrap = 0, playerCredits = 0, completedContracts = 0;
        std::string homeVillageId;
        bool saveSucceeded = true;
        std::vector<Village> villages;
        std::vector<Npc> npcs;
        std::vector<Monster> monsters;
    };

    std::string Serialize(const Snapshot& snapshot);
}
