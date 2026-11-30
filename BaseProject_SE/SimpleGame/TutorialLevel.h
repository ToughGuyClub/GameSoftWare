#pragma once
#include "Renderer.h"
#include "PlayerProgress.h"
#include "ExpeditionProgress.h"
#include "WorldLayout.h"
#include "GameActors.h"
#include "SceneGraph.h"
#include "MonitorSnapshot.h"
#include <array>
#include <map>
#include <set>

class TutorialLevel
{
public:
    struct RenderProfile
    {
        double worldMilliseconds = 0;
        double postMilliseconds = 0;
        double interfaceMilliseconds = 0;
        double uploadMilliseconds = 0;
        size_t visibleWorldActors = 0;
        size_t visitedWorldActors = 0;
    };
    explicit TutorialLevel(bool freshMap = false);
    void Prepare(Renderer& r);
    void Update(float dt);
    void Draw(Renderer& r);
    const RenderProfile& LastRenderProfile() const
    {
        return renderProfile;
    }
    size_t DistanceFieldBuilds() const
    {
        return distanceFieldBuilds;
    }
    void SetFrameTiming(double fps, double frameMilliseconds);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void MouseMove(Vec2 point);
    void MouseButton(bool down);
    void ClearInput();
    bool SaveProgress();
    Monitoring::Snapshot CaptureMonitorSnapshot() const;

private:
    using Kind = PropActor::Kind;
    using Object = PropActor;
    using Zombie = ZombieActor;
    using Bolt = BoltActor;
    using Burst = BurstActor;
    SceneGraph scene;
    Actor* staticRoot = nullptr;
    Actor* dynamicRoot = nullptr;
    Actor* atmosphereRoot = nullptr;
    Actor* interfaceRoot = nullptr;
    PlayerActor* playerActor = nullptr;
    CallbackActor* targetActor = nullptr;
    Actor* minimapActor = nullptr;
    std::array<Actor*, WorldLayout::ChunkCount> chunks{};
    std::array<ActorId, VillageLayout::Count> villageAdministrators{};
    WorldLayout layout;
    PlayerProgress growth;
    ExpeditionProgress expedition;
    std::set<int> collectedSupplies;
    float autosaveTime = 0;
    bool lastSaveSucceeded = true;
    ContactSystem contacts;
    std::uint64_t monitorWorldRevision = 0;
    std::vector<Object*> objects;
    std::vector<NpcActor*> npcs;
    std::vector<Zombie*> zombies;
    std::vector<Bolt*> bolts;
    std::vector<Burst*> bursts;
    std::vector<Vec2> spawnPoints;
    mutable std::map<int, std::vector<int>> sharedMonsterPaths;
    std::array<bool, 256> keys{};
    Vec2 camera{0, 0}, facing{0, 1}, mouse{640, 300};
    float elapsed = 0, worldTime = 0, stride = 0, shotCooldown = 0, hurtTime = 0, health = 100;
    float travelled = 0, respawnTime = 0, perceptionTime = 0, noticeTime = 0;
    int kills = 0, pickups = 0, wave = 1, nextSpawn = 0;
    bool moving = false, paused = false, help = false, showMap = true, trigger = false, mouseAim = false;
    bool statsOpen = false, trainingComplete = false, modelsPrepared = false, modelCacheSaved = true;
    bool journalOpen = false;
    int trackedVillage = 0;
    bool confirmNewMap = false;
    std::string notice;
    std::string frameTimingText = "FPS 측정 중...";
    RenderProfile renderProfile;
    mutable size_t distanceFieldBuilds = 0;
    std::vector<std::string> dialogue;
    std::string speaker;
    int dialogueLine = 0, selected = -1;
    static constexpr int MonsterPopulation = 100;
    void Reset(bool freshMap);
    void BuildScene();
    Actor* ChunkAt(Vec2 position) const;
    Vec2 PlayerPosition() const
    {
        return playerActor->Position();
    }
    void SpawnBurst(Vec2 position);
    void BuildWorld();
    void SpawnWave();
    void SpawnResidents();
    void BuildVillages();
    std::vector<ContactBody> ContactBodies() const;
    void UpdateContacts(float dt);
    void UpdateNpcs(float dt);
    void UpdateGuardCombat(NpcActor& npc, float dt);
    Vec2 Navigate(Vec2 from, Vec2 destination, CharacterNavigation& navigation, float speed, float dt,
                  bool avoidRefuges = false) const;
    void TalkToNpc(NpcActor& npc);
    void UpdateExploration();
    void TalkContracts(NpcActor& npc);
    void UseVillageService();
    void RestAtVillage();
    bool LoadProgress();
    int SupplyKey(const Object& object) const;
    std::string ContractObjective(int village) const;
    void ReportDefeat(const ContactBody& victim);
    void DamageZombie(Zombie& zombie, float damage, ActorId attacker);
    void SelectInteraction();
    void AddExperience(int amount);
    void Allocate(PlayerProgress::Stat stat);
    void CheckTraining();
    bool CanStand(Vec2 p, float radius = .22f) const;
    void Interact();
    void UpdateCombat(float dt);
    void Shoot();
    bool Target(Vec2& position) const;
    std::string Objective() const;
    Vec2 Screen(Vec2 world, float z = 0) const;
    void DrawHud(Renderer& r);
    void DrawStats(Renderer& r);
    void DrawJournal(Renderer& r);
    void DrawOverlays(Renderer& r);
    void DrawMinimap(Renderer& r);
    void DrawMinimapContents(Renderer& r);
};
