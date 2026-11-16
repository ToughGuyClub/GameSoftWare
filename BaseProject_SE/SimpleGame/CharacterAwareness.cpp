#include "stdafx.h"
#include "CharacterAwareness.h"
#include <utility>
#include "VillageLayout.h"

namespace
{
    constexpr size_t MemoryLimit = 64;
    constexpr float CellSize = 4;
    constexpr unsigned int MaxHops = 3;
    std::uint64_t CellKey(int x, int y)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(y);
    }
    void Deliver(const std::vector<CharacterMemory>& reports, const ContactBody& sender, const ContactBody& receiver,
                 float now)
    {
        for (const auto& report : reports)
        {
            receiver.awareness->Receive(report, receiver.id, sender.id, sender.name, now);
        }
    }
}

float CharacterMemory::Confidence(float now) const
{
    float lifetime = expiresAt - observedAt;
    if (lifetime <= 0 || now >= expiresAt)
    {
        return 0;
    }
    return reliability * (std::max)(0.f, (std::min)(1.f, (expiresAt - now) / lifetime));
}

CharacterAwareness::CharacterAwareness(AwarenessProfile profile) : profile(profile)
{
}

const AwarenessProfile& CharacterAwareness::Profile() const
{
    return profile;
}

const std::vector<CharacterMemory>& CharacterAwareness::Memories() const
{
    return memories;
}

const CharacterMemory* CharacterAwareness::Find(ActorId subject) const
{
    for (const auto& memory : memories)
    {
        if (memory.subject == subject)
        {
            return &memory;
        }
    }
    return nullptr;
}

const CharacterMemory* CharacterAwareness::Nearest(CharacterKind kind, Vec2 from, float now) const
{
    const CharacterMemory* result = nullptr;
    float best = 1.e9f;
    for (const auto& memory : memories)
    {
        if (memory.kind != kind || !memory.alive || memory.Confidence(now) < .15f)
        {
            continue;
        }
        float distance = Length(memory.position - from);
        if (distance < best)
        {
            best = distance;
            result = &memory;
        }
    }
    return result;
}

const CharacterMemory* CharacterAwareness::ZombiePrey(Vec2 from, float now) const
{
    const CharacterMemory* best = nullptr;
    float bestDistance = 0;
    for (const auto& memory : memories)
    {
        if ((memory.kind != CharacterKind::Player && memory.kind != CharacterKind::Survivor) ||
            !memory.alive || memory.hops != 0 || memory.Confidence(now) < .15f ||
            VillageLayout::IsRefuge(memory.position))
        {
            continue;
        }
        float distance = Length(memory.position - from);
        if (!best || (memory.visible && !best->visible) ||
            (memory.visible == best->visible && distance < bestDistance))
        {
            best = &memory;
            bestDistance = distance;
        }
    }
    return best;
}

void CharacterAwareness::BeginObservation(float now)
{
    memories.erase(std::remove_if(memories.begin(), memories.end(),
                                  [now](const CharacterMemory& memory)
                                  {
                                      return memory.expiresAt <= now;
                                  }),
                   memories.end());
    for (auto& memory : memories)
    {
        memory.visible = false;
    }
}

void CharacterAwareness::Store(CharacterMemory memory)
{
    for (auto& existing : memories)
    {
        if (existing.subject == memory.subject)
        {
            existing = std::move(memory);
            return;
        }
    }
    if (memories.size() >= MemoryLimit)
    {
        auto oldest = std::min_element(memories.begin(), memories.end(),
                                       [](const CharacterMemory& a, const CharacterMemory& b)
                                       {
                                           return a.observedAt < b.observedAt;
                                       });
        memories.erase(oldest);
    }
    memories.push_back(std::move(memory));
}

void CharacterAwareness::Observe(ActorId self, ActorId subject, CharacterKind kind, const std::string& name,
                                 Vec2 position, float now, bool alive)
{
    if (self == subject || !subject)
    {
        return;
    }
    CharacterMemory memory;
    memory.subject = subject;
    memory.witness = self;
    memory.kind = kind;
    memory.name = name;
    memory.position = position;
    memory.observedAt = now;
    memory.expiresAt = now + profile.memorySeconds;
    memory.alive = alive;
    memory.visible = alive;
    Store(std::move(memory));
}

bool CharacterAwareness::Receive(const CharacterMemory& report, ActorId self, ActorId speaker,
                                 const std::string& speakerName, float now)
{
    if (!profile.sharesRumors || report.subject == self || report.witness == self || !report.subject ||
        report.hops >= MaxHops || report.observedAt > now || report.Confidence(now) * .75f < .15f)
    {
        return false;
    }
    const auto* existing = Find(report.subject);
    // 같은 관측을 다시 듣는 것으로 시간이나 신뢰도가 갱신되지 않는다.
    if (existing && (existing->visible || existing->observedAt > report.observedAt ||
                     (existing->observedAt == report.observedAt && existing->reliability >= report.reliability * .75f)))
    {
        return false;
    }
    CharacterMemory memory = report;
    memory.informant = speaker;
    memory.informantName = speakerName;
    memory.hops++;
    memory.reliability *= .75f;
    memory.expiresAt = (std::min)(report.expiresAt, report.observedAt + profile.memorySeconds);
    memory.visible = false;
    if (memory.Confidence(now) < .15f)
    {
        return false;
    }
    Store(std::move(memory));
    return true;
}

bool ContactSystem::Pair::operator==(const Pair& other) const
{
    return a == other.a && b == other.b;
}

size_t ContactSystem::PairHash::operator()(const Pair& pair) const
{
    return std::hash<ActorId>{}(pair.a) ^ (std::hash<ActorId>{}(pair.b) << 1);
}

void ContactSystem::Reset()
{
    nextConversation.clear();
}

bool ContactSystem::CanTalk(const ContactBody& a, const ContactBody& b, const SightTest& clearSight)
{
    return a.id != b.id && a.awareness && b.awareness && a.awareness->Profile().sharesRumors &&
           b.awareness->Profile().sharesRumors &&
           Length(a.position - b.position) <=
               (std::min)(a.awareness->Profile().conversationRadius, b.awareness->Profile().conversationRadius) &&
           clearSight(a.position, b.position);
}

bool ContactSystem::Converse(const ContactBody& a, const ContactBody& b, float now, const SightTest& clearSight) const
{
    if (!CanTalk(a, b, clearSight))
    {
        return false;
    }
    const auto reportsA = a.awareness->Memories();
    const auto reportsB = b.awareness->Memories();
    Deliver(reportsA, a, b, now);
    Deliver(reportsB, b, a, now);
    return true;
}

void ContactSystem::Update(const std::vector<ContactBody>& bodies, float now, const SightTest& clearSight,
                           const Conversation& onConversation)
{
    std::unordered_map<std::uint64_t, std::vector<size_t>> cells;
    for (size_t i = 0; i < bodies.size(); ++i)
    {
        const auto& body = bodies[i];
        if (!body.awareness)
        {
            continue;
        }
        body.awareness->BeginObservation(now);
        cells[CellKey(static_cast<int>(std::floor(body.position.x / CellSize)),
                      static_cast<int>(std::floor(body.position.y / CellSize)))]
            .push_back(i);
    }
    for (auto it = nextConversation.begin(); it != nextConversation.end();)
    {
        if (it->second <= now)
        {
            it = nextConversation.erase(it);
        }
        else
        {
            ++it;
        }
    }
    std::vector<std::pair<size_t, size_t>> conversations;
    for (size_t i = 0; i < bodies.size(); ++i)
    {
        const auto& observer = bodies[i];
        if (!observer.awareness)
        {
            continue;
        }
        const auto& profile = observer.awareness->Profile();
        float radius = (std::max)(profile.sightRadius, profile.conversationRadius);
        int minX = static_cast<int>(std::floor((observer.position.x - radius) / CellSize));
        int maxX = static_cast<int>(std::floor((observer.position.x + radius) / CellSize));
        int minY = static_cast<int>(std::floor((observer.position.y - radius) / CellSize));
        int maxY = static_cast<int>(std::floor((observer.position.y + radius) / CellSize));
        for (int y = minY; y <= maxY; ++y)
        {
            for (int x = minX; x <= maxX; ++x)
            {
                auto cell = cells.find(CellKey(x, y));
                if (cell == cells.end())
                {
                    continue;
                }
                for (size_t j : cell->second)
                {
                    const auto& other = bodies[j];
                    if (i == j)
                    {
                        continue;
                    }
                    if (Length(other.position - observer.position) <= profile.sightRadius &&
                        clearSight(observer.position, other.position))
                    {
                        observer.awareness->Observe(observer.id, other.id, other.kind, other.name, other.position, now);
                    }
                    Pair key{(std::min)(observer.id, other.id), (std::max)(observer.id, other.id)};
                    if (i < j && nextConversation.find(key) == nextConversation.end() &&
                        CanTalk(observer, other, clearSight))
                    {
                        conversations.push_back({i, j});
                        nextConversation[key] = now + 2;
                    }
                }
            }
        }
    }
    // 모든 발신 내용을 먼저 고정한다. 한 번의 갱신에서 A → B → C로 즉시 전파될 수 없다.
    std::vector<std::vector<CharacterMemory>> outgoing(bodies.size());
    for (size_t i = 0; i < bodies.size(); ++i)
    {
        if (bodies[i].awareness && bodies[i].awareness->Profile().sharesRumors)
        {
            outgoing[i] = bodies[i].awareness->Memories();
        }
    }
    for (const auto& pair : conversations)
    {
        Deliver(outgoing[pair.first], bodies[pair.first], bodies[pair.second], now);
        Deliver(outgoing[pair.second], bodies[pair.second], bodies[pair.first], now);
        if (onConversation)
        {
            onConversation(bodies[pair.first].id, bodies[pair.second].id);
        }
    }
}

void ContactSystem::WitnessDefeat(const ContactBody& victim, const std::vector<ContactBody>& witnesses, float now,
                                  const SightTest& clearSight) const
{
    for (const auto& observer : witnesses)
    {
        if (observer.awareness && observer.id != victim.id &&
            Length(observer.position - victim.position) <= observer.awareness->Profile().sightRadius &&
            clearSight(observer.position, victim.position))
        {
            observer.awareness->Observe(observer.id, victim.id, victim.kind, victim.name, victim.position, now, false);
        }
    }
}
