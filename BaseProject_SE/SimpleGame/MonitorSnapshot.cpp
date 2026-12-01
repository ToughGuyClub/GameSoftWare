#include "stdafx.h"
#include "MonitorSnapshot.h"
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace
{
    // UTF-8 바이트는 보존하고 JSON 예약 문자와 제어 문자만 이스케이프한다.
    std::string Quote(const std::string& value)
    {
        const char* hex = "0123456789abcdef";
        std::string out = "\"";
        for (unsigned char c : value)
        {
            if (c == '"' || c == '\\')
            {
                out += '\\';
                out += static_cast<char>(c);
            }
            else if (c < 32)
            {
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 15];
            }
            else
            {
                out += static_cast<char>(c);
            }
        }
        return out + '"';
    }

    struct Json
    {
        std::ostringstream out;
        Json()
        {
            out.imbue(std::locale::classic());
            out << std::boolalpha << std::setprecision(7);
        }
        void Number(double value)
        {
            if (std::isfinite(value))
            {
                out << value;
            }
            else
            {
                out << "null";
            }
        }
        void Point(Monitoring::Position value)
        {
            out << "{\"x\":";
            Number(value.x);
            out << ",\"y\":";
            Number(value.y);
            out << '}';
        }
    };
}

std::string Monitoring::Serialize(const Snapshot& s)
{
    Json json;
    auto& o = json.out;
    o << "{\"schemaVersion\":1,\"type\":\"world.snapshot\",\"worldId\":" << Quote(s.worldId)
      << ",\"worldName\":" << Quote(s.worldName) << ",\"instanceId\":" << Quote(s.instanceId)
      << ",\"sequence\":" << s.sequence << ",\"worldRevision\":" << s.worldRevision
      << ",\"capturedAtUnixMs\":" << s.capturedAtUnixMs << ",\"worldTimeSeconds\":";
    json.Number(s.worldTime);
    o << ",\"simulationState\":" << Quote(s.simulationState)
      << ",\"capabilities\":{\"npcHealth\":true,\"expedition\":true,\"worldTravel\":false,\"readOnly\":true}"
      << ",\"map\":{\"seed\":" << s.seed << ",\"side\":" << s.mapSide
      << ",\"coordinates\":\"world-tile-xy\",\"halfExtent\":";
    json.Number(s.mapHalfExtent);
    o << "},\"totals\":{\"npcs\":" << s.npcs.size() << ",\"monsters\":" << s.monsters.size()
      << ",\"villages\":" << s.villages.size() << ",\"monsterCapacity\":" << s.monsterCapacity
      << ",\"kills\":" << s.kills << ",\"npcsOutside\":" << s.npcsOutside
      << ",\"monstersOutside\":" << s.monstersOutside << ",\"actors\":" << s.actors << "},\"performance\":{\"fps\":";
    json.Number(s.frame.fps);
    o << ",\"frameMs\":";
    json.Number(s.frame.milliseconds);
    o << ",\"drawCalls\":" << s.frame.drawCalls << ",\"worldDrawCalls\":" << s.frame.worldDrawCalls
      << ",\"uiDrawCalls\":" << s.frame.uiDrawCalls << ",\"postDrawCalls\":" << s.frame.postDrawCalls
      << ",\"submittedActors\":" << s.submitted << ",\"culledBranches\":" << s.culledBranches
      << "},\"runtime\":{\"focused\":" << s.frame.focused
      << ",\"backgroundSimulation\":" << s.frame.backgroundSimulation << "},\"player\":{\"id\":" << Quote(s.playerId)
      << ",\"position\":";
    json.Point(s.playerPosition);
    o << ",\"health\":";
    json.Number(s.playerHealth);
    o << ",\"maxHealth\":";
    json.Number(s.playerMaxHealth);
    o << ",\"level\":" << s.playerLevel << ",\"experience\":" << s.playerExperience
      << ",\"availablePoints\":" << s.playerPoints
      << ",\"expedition\":{\"medicine\":" << s.playerMedicine << ",\"scrap\":" << s.playerScrap
      << ",\"credits\":" << s.playerCredits << ",\"completedContracts\":" << s.completedContracts
      << ",\"homeVillageId\":" << Quote(s.homeVillageId) << ",\"saveSucceeded\":" << s.saveSucceeded
      << "}},\"villages\":[";
    bool first = true;
    for (const auto& v : s.villages)
    {
        if (!first)
        {
            o << ',';
        }
        first = false;
        o << "{\"id\":" << Quote(v.id) << ",\"name\":" << Quote(v.name) << ",\"center\":";
        json.Point(v.center);
        o << ",\"extent\":";
        json.Number(v.extent);
        o << ",\"watchRadius\":";
        json.Number(v.watchRadius);
        o << ",\"status\":" << Quote(v.status) << ",\"mood\":{\"score\":" << v.moodScore
          << ",\"label\":" << Quote(v.moodLabel) << "},\"administrator\":{\"id\":" << Quote(v.administratorId)
          << ",\"name\":" << Quote(v.administratorName) << ",\"active\":" << v.administratorActive
          << ",\"present\":" << v.administratorPresent << "},\"residents\":" << v.residents
          << ",\"present\":" << v.present << ",\"visitors\":" << v.visitors << ",\"away\":" << v.away
          << ",\"inactive\":" << v.inactive << ",\"monstersInside\":" << v.monstersInside
          << ",\"monstersNearby\":" << v.monstersNearby << ",\"alertedResidents\":" << v.alertedResidents
          << ",\"supplies\":" << v.supplies << ",\"receivedSupplies\":" << v.receivedSupplies
          << ",\"sentSupplies\":" << v.sentSupplies << ",\"supportingGuards\":" << v.supportingGuards
          << ",\"expedition\":{\"discovered\":" << v.discovered << ",\"reputation\":" << v.playerReputation
          << ",\"stage\":" << v.questStage << ",\"kills\":" << v.questKills
          << ",\"objective\":" << Quote(v.questObjective) << "}}";
    }
    o << "],\"npcs\":[";
    first = true;
    for (const auto& n : s.npcs)
    {
        if (!first)
        {
            o << ',';
        }
        first = false;
        o << "{\"id\":" << Quote(n.id) << ",\"name\":" << Quote(n.name) << ",\"role\":" << Quote(n.role)
          << ",\"roleLabel\":" << Quote(n.roleLabel) << ",\"activity\":" << Quote(n.activity)
          << ",\"activityLabel\":" << Quote(n.activityLabel) << ",\"homeVillageId\":" << Quote(n.homeVillageId)
          << ",\"currentVillageId\":" << Quote(n.currentVillageId) << ",\"position\":";
        json.Point(n.position);
        o << ",\"destination\":";
        json.Point(n.destination);
        o << ",\"active\":" << n.active << ",\"moving\":" << n.moving << ",\"health\":";
        json.Number(n.health);
        o << ",\"maxHealth\":";
        json.Number(n.maxHealth);
        o << ",\"sightRadius\":";
        json.Number(n.sightRadius);
        o << ",\"visibleCharacters\":" << n.visibleCharacters << ",\"knownThreats\":" << n.knownThreats
          << ",\"ammunition\":" << n.ammunition << ",\"defeatedMonsters\":" << n.defeatedMonsters
          << ",\"cargo\":" << n.cargo << ",\"deliveries\":" << n.deliveries << ",\"helpRequests\":" << n.helpRequests
          << ",\"supportVillageId\":" << Quote(n.supportVillageId) << ",\"lastExchange\":" << Quote(n.lastExchange)
          << ",\"memories\":[";
        bool firstMemory = true;
        for (const auto& m : n.memories)
        {
            if (!firstMemory)
            {
                o << ',';
            }
            firstMemory = false;
            o << "{\"subjectId\":" << Quote(m.subjectId) << ",\"name\":" << Quote(m.name)
              << ",\"kind\":" << Quote(m.kind) << ",\"position\":";
            json.Point(m.position);
            o << ",\"witnessId\":" << Quote(m.witnessId) << ",\"informantId\":" << Quote(m.informantId)
              << ",\"informantName\":" << Quote(m.informantName) << ",\"hops\":" << m.hops
              << ",\"visible\":" << m.visible << ",\"alive\":" << m.alive << ",\"ageSeconds\":";
            json.Number(m.ageSeconds);
            o << ",\"confidence\":";
            json.Number(m.confidence);
            o << '}';
        }
        o << "]}";
    }
    o << "],\"monsters\":[";
    first = true;
    for (const auto& m : s.monsters)
    {
        if (!first)
        {
            o << ',';
        }
        first = false;
        o << "{\"id\":" << Quote(m.id) << ",\"activity\":" << Quote(m.activity)
          << ",\"currentVillageId\":" << Quote(m.currentVillageId) << ",\"position\":";
        json.Point(m.position);
        o << ",\"health\":";
        json.Number(m.health);
        o << ",\"maxHealth\":";
        json.Number(m.maxHealth);
        o << '}';
    }
    o << "]}";
    return o.str();
}
