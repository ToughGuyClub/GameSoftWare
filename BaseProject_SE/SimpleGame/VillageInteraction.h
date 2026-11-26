#pragma once
#include "NpcBehavior.h"
#include "VillageLayout.h"
#include <array>

struct VillageHelpRequest
{
    int village = -1;
    ActorId issuer = 0, informant = 0;
    float issuedAt = -1, expiresAt = 0, reliability = 1;
    unsigned int hops = 0;
    bool Valid(float now) const;
};

// 각 NPC가 자기 보급품과 받은 요청을 소유한다. 마을 전체가 읽는 공유 명령판은 없다.
class VillageInteraction
{
public:
    using Requests = std::array<VillageHelpRequest, VillageLayout::Count>;
    VillageInteraction(NpcRole role, int home);
    void ObserveThreats(ActorId self, const CharacterAwareness& awareness, float now);
    void Receive(const Requests& outgoing, ActorId speaker, float now);
    void Work(float dt, bool repairing);
    // 호출자는 실제 근접 대화가 성립한 NPC 쌍만 전달해야 한다.
    bool Meet(VillageInteraction& other);
    bool ConsumeRound();
    void ReceivePlayerSupplies();
    const Requests& KnownRequests() const;
    int Ammo() const;
    int Stock() const;
    int Cargo() const;
    int CargoOrigin() const;
    int Deliveries() const;
    int ReceivedSupplies() const;
    int SentSupplies() const;

private:
    NpcRole role;
    int home;
    Requests requests{};
    int ammunition = 0, stock = 0, cargo = 0, cargoOrigin = -1;
    int deliveries = 0, receivedSupplies = 0, sentSupplies = 0;
    float nextRequest = 0, workSeconds = 0;
};
