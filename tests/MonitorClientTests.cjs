const test = require("node:test");
const assert = require("node:assert/strict");
const model = require("../BaseProject_SE/SimpleGame/Monitor/monitor.js");

function sample()
{
    return {
        schemaVersion: 1, type: "world.snapshot", worldId: "refuge-seven", instanceId: "session-1",
        worldName: "테스트 월드", sequence: 10, worldRevision: 1, capturedAtUnixMs: 1700000000000, worldTimeSeconds: 20,
        map: {halfExtent: 51.5, side: 103}, totals: {}, performance: {}, runtime: {}, player: {position: {x: 0, y: 0}},
        villages: [{id: "village-0", center: {x: 0, y: 0}, extent: 10, administrator: {}}],
        npcs: [{id: "18446744073709551615", name: "알파", roleLabel: "최고관리자", activity: "resting", activityLabel: "휴식",
            homeVillageId: "village-0", position: {x: 1, y: 2}, destination: {x: 3, y: 4}, active: true, memories: []}],
        monsters: []
    };
}

test("한글과 64비트 Actor ID 문자열을 보존한다", () =>
{
    const snapshot = model.validate(JSON.parse(JSON.stringify(sample())));
    assert.equal(snapshot.npcs[0].id, "18446744073709551615");
    assert.equal(snapshot.npcs[0].name, "알파");
});

test("탐험 확장 필드를 보존하며 이전 v1 스냅샷도 읽는다", () =>
{
    const snapshot = sample();
    snapshot.player.expedition = {medicine: 2, scrap: 3, credits: 18, completedContracts: 1,
        homeVillageId: "village-0", saveSucceeded: false};
    snapshot.villages[0].expedition = {discovered: true, reputation: 30, stage: 4, kills: 5,
        objective: "지역 의뢰 완료"};
    snapshot.npcs[0].health = 42;
    snapshot.npcs[0].maxHealth = 60;
    const decoded = model.validate(JSON.parse(JSON.stringify(snapshot)));
    assert.equal(decoded.player.expedition.saveSucceeded, false);
    assert.equal(decoded.villages[0].expedition.objective, "지역 의뢰 완료");
    assert.equal(decoded.npcs[0].health, 42);
    assert.equal(model.validate(sample()).player.expedition, undefined);
});

test("같은 실행의 중복·역순 메시지를 무시하고 재시작을 받아들인다", () =>
{
    const previous = sample(), next = sample();
    assert.equal(model.accept(previous, next), false);
    next.sequence = 9;
    assert.equal(model.accept(previous, next), false);
    next.sequence = 11;
    assert.equal(model.accept(previous, next), true);
    next.sequence = 1;
    next.instanceId = "session-2";
    assert.equal(model.accept(previous, next), true);
    next.instanceId = previous.instanceId;
    next.worldId = "another-world";
    assert.equal(model.accept(previous, next), true);
});

test("지원하지 않는 계약·중복 ID·비정상 좌표를 거부한다", () =>
{
    for (const mutate of [s => s.schemaVersion = 2, s => s.npcs.push({...s.npcs[0]}), s => s.npcs[0].position.x = NaN,
        s => s.sequence = -1, s => s.map.halfExtent = 0, s => s.npcs[0].memories = [{position: {x: null, y: 0}}]])
    {
        const s = sample(); mutate(s);
        assert.throws(() => model.validate(s));
    }
});

test("소속 마을과 한글 이름·역할·행동으로 필터링한다", () =>
{
    const s = sample();
    assert.equal(model.filterNpcs(s, "village-0", "  관리  ").length, 1);
    assert.equal(model.filterNpcs(s, "village-1", "알파").length, 0);
    assert.equal(model.filterNpcs(s, "", "휴식").length, 1);
    assert.equal(model.filterNpcs(s, "", "없는 이름").length, 0);
});

test("맵 재생성은 삭제·사망으로 오인하지 않는다", () =>
{
    const previous = sample(), next = sample();
    next.worldRevision++;
    next.npcs = [];
    assert.deepEqual(model.changes(previous, next), ["새 월드 상태 · 맵과 캐릭터가 재생성되었습니다."]);
});

test("좌표 갱신은 로그를 채우지 않고 행동 변화·제거·몹 감소는 기록한다", () =>
{
    const previous = sample(), next = sample();
    next.npcs[0].position.x = 7;
    assert.deepEqual(model.changes(previous, next), []);
    next.npcs[0].activity = "patrolling";
    next.npcs[0].activityLabel = "순찰";
    assert.deepEqual(model.changes(previous, next), ["알파 · 휴식 → 순찰"]);
    next.npcs = [];
    previous.monsters = [{id: "2"}];
    assert.deepEqual(model.changes(previous, next), ["알파 · 월드 목록에서 제거됨", "살아 있는 몹 1 → 0"]);
});

test("직사각형 지도에서도 x/y가 같은 배율이고 경계를 벗어나지 않는다", () =>
{
    const center = model.project({x: 0, y: 0}, 51.5, 600, 400);
    assert.equal(center.x, 300); assert.equal(center.y, 200);
    const corner = model.project({x: 51.5, y: 51.5}, 51.5, 600, 400);
    assert.equal(corner.x - center.x, corner.y - center.y);
    assert.equal(corner.y, 368);
});

test("교역 완료와 지원 요청 수락을 변화 기록에 표시한다", () =>
{
    const previous = sample(), next = sample();
    previous.npcs[0].deliveries = 2;
    next.npcs[0].deliveries = 3;
    next.npcs[0].supportVillageId = "village-0";
    next.villages[0].name = "중앙 재가동촌";
    assert.deepEqual(model.changes(previous, next), ["알파 · 마을 간 보급품 전달 완료", "알파 · 중앙 재가동촌 지원 요청 수락"]);
});
