#include "stdafx.h"
#include "VillageInteraction.h"

void VillageInteraction::ReceivePlayerSupplies()
{
    if (role == NpcRole::Administrator)
    {
        int received = (std::min)(3, 36 - stock);
        stock += received;
        receivedSupplies += received;
    }
}

bool VillageHelpRequest::Valid(float now) const
{
    return village >= 0 && village < VillageLayout::Count && issuer != 0 && issuedAt <= now && now < expiresAt &&
           reliability >= .4f && hops <= 3;
}

VillageInteraction::VillageInteraction(NpcRole role, int home) : role(role), home(home)
{
    stock = role == NpcRole::Administrator ? 18 : 0;
    ammunition = role == NpcRole::Guard ? 18 : 0;
}

void VillageInteraction::ObserveThreats(ActorId self, const CharacterAwareness& awareness, float now)
{
    if ((role != NpcRole::Administrator && role != NpcRole::Guard) || now < nextRequest)
    {
        return;
    }
    int threats = 0;
    float newest = -1;
    for (const auto& memory : awareness.Memories())
    {
        if (memory.kind == CharacterKind::Zombie && memory.alive && memory.Confidence(now) >= .3f &&
            now - memory.observedAt <= 20 && Length(memory.position - VillageLayout::Villages()[home].center) <= 16)
        {
            ++threats;
            newest = (std::max)(newest, memory.observedAt);
        }
    }
    // 오래된 같은 관측을 다시 읽는 것으로 요청을 무한 재발행하지 않는다.
    if ((threats < 2 && !(role == NpcRole::Guard && ammunition <= 4 && threats > 0)) ||
        newest <= requests[home].issuedAt)
    {
        return;
    }
    VillageHelpRequest request;
    request.village = home;
    request.issuer = self;
    request.issuedAt = now;
    request.expiresAt = now + 180;
    requests[home] = request;
    nextRequest = now + 60;
}

void VillageInteraction::Receive(const Requests& outgoing, ActorId speaker, float now)
{
    for (const auto& request : outgoing)
    {
        if (!request.Valid(now) || request.hops >= 3)
        {
            continue;
        }
        auto& known = requests[request.village];
        if (known.issuedAt > request.issuedAt ||
            (known.issuedAt == request.issuedAt && known.reliability >= request.reliability * .8f))
        {
            continue;
        }
        VillageHelpRequest copy = request;
        copy.informant = speaker;
        ++copy.hops;
        copy.reliability *= .8f;
        if (copy.Valid(now))
        {
            known = copy;
        }
    }
}

void VillageInteraction::Work(float dt, bool repairing)
{
    if (role != NpcRole::Engineer || !repairing || cargo >= 3)
    {
        return;
    }
    workSeconds += dt;
    if (workSeconds >= 20)
    {
        workSeconds -= 20;
        ++cargo;
        cargoOrigin = home;
    }
}

bool VillageInteraction::Meet(VillageInteraction& other)
{
    if (role != NpcRole::Administrator)
    {
        return other.role == NpcRole::Administrator && other.Meet(*this);
    }
    bool changed = false;
    if (other.role == NpcRole::Courier && other.cargo > 0 && other.cargoOrigin != home)
    {
        int units = (std::min)(other.cargo, 36 - stock);
        stock += units;
        other.cargo -= units;
        receivedSupplies += units;
        if (units > 0)
        {
            ++other.deliveries;
            changed = true;
        }
    }
    if (other.role == NpcRole::Engineer && other.home == home && other.cargo > 0)
    {
        int units = (std::min)(other.cargo, 36 - stock);
        stock += units;
        other.cargo -= units;
        changed = units > 0;
    }
    // 물자가 부족한 마을에서 방금 하역한 물자를 곧바로 다시 빼앗지 않는다.
    if (other.role == NpcRole::Courier && other.cargo == 0 && stock >= 9)
    {
        stock -= 3;
        sentSupplies += 3;
        other.cargo = 3;
        other.cargoOrigin = home;
        changed = true;
    }
    if (other.role == NpcRole::Guard && other.ammunition <= 4 && stock > 0)
    {
        --stock;
        other.ammunition = 18;
        changed = true;
    }
    return changed;
}

bool VillageInteraction::ConsumeRound()
{
    if (role != NpcRole::Guard || ammunition <= 0)
    {
        return false;
    }
    --ammunition;
    return true;
}

const VillageInteraction::Requests& VillageInteraction::KnownRequests() const
{
    return requests;
}
int VillageInteraction::Ammo() const
{
    return ammunition;
}
int VillageInteraction::Stock() const
{
    return stock;
}
int VillageInteraction::Cargo() const
{
    return cargo;
}
int VillageInteraction::CargoOrigin() const
{
    return cargoOrigin;
}
int VillageInteraction::Deliveries() const
{
    return deliveries;
}
int VillageInteraction::ReceivedSupplies() const
{
    return receivedSupplies;
}
int VillageInteraction::SentSupplies() const
{
    return sentSupplies;
}
