#pragma once
#include "SceneTypes.h"
#include <functional>
#include <string>
#include <unordered_map>

enum class CharacterKind
{
    Player,
    Survivor,
    Zombie
};

// 좌표는 현재 위치가 아니라 관측 당시의 위치다. Actor 포인터를 보관하지 않는다.
struct CharacterMemory
{
    ActorId subject = 0, witness = 0, informant = 0;
    CharacterKind kind = CharacterKind::Survivor;
    std::string name, informantName;
    Vec2 position;
    float observedAt = 0, expiresAt = 0, reliability = 1;
    unsigned int hops = 0;
    bool alive = true, visible = false;
    float Confidence(float now) const;
};

struct AwarenessProfile
{
    float sightRadius = 6, conversationRadius = 2.2f, memorySeconds = 90;
    bool sharesRumors = true;
};

class CharacterAwareness
{
public:
    explicit CharacterAwareness(AwarenessProfile profile = {});
    const AwarenessProfile& Profile() const;
    const std::vector<CharacterMemory>& Memories() const;
    const CharacterMemory* Find(ActorId subject) const;
    const CharacterMemory* Nearest(CharacterKind kind, Vec2 from, float now) const;
    const CharacterMemory* ZombiePrey(Vec2 from, float now) const;
    void BeginObservation(float now);
    void Observe(ActorId self, ActorId subject, CharacterKind kind, const std::string& name, Vec2 position, float now,
                 bool alive = true);
    bool Receive(const CharacterMemory& report, ActorId self, ActorId speaker, const std::string& speakerName,
                 float now);

private:
    AwarenessProfile profile;
    std::vector<CharacterMemory> memories;
    void Store(CharacterMemory memory);
};

// 물리적인 접촉 후보만 제공한다. 이 스냅샷은 AI 의사결정 코드에 전달하지 않는다.
struct ContactBody
{
    ActorId id;
    CharacterKind kind;
    std::string name;
    Vec2 position;
    CharacterAwareness* awareness;
};

class ContactSystem
{
public:
    using SightTest = std::function<bool(Vec2, Vec2)>;
    using Conversation = std::function<void(ActorId, ActorId)>;
    void Reset();
    void Update(const std::vector<ContactBody>& bodies, float now, const SightTest& clearSight,
                const Conversation& onConversation = {});
    bool Converse(const ContactBody& a, const ContactBody& b, float now, const SightTest& clearSight) const;
    void WitnessDefeat(const ContactBody& victim, const std::vector<ContactBody>& witnesses, float now,
                       const SightTest& clearSight) const;

private:
    struct Pair
    {
        ActorId a, b;
        bool operator==(const Pair& other) const;
    };
    struct PairHash
    {
        size_t operator()(const Pair& pair) const;
    };
    std::unordered_map<Pair, float, PairHash> nextConversation;
    static bool CanTalk(const ContactBody& a, const ContactBody& b, const SightTest& clearSight);
};
