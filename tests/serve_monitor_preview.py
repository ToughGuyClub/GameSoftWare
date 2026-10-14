"""게임을 실행하지 않는 HTML 검토용 서버. 모든 수치는 샘플이며 5분 뒤 종료한다."""
import json
import math
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ASSETS = Path(__file__).resolve().parents[1] / "BaseProject_SE" / "SimpleGame" / "Monitor"
STARTED = time.monotonic()


def snapshot():
    elapsed = time.monotonic() - STARTED
    villages, npcs = [], []
    roles = [("administrator", "최고관리자", "inspecting", "시찰"), ("guard", "경비병", "patrolling", "순찰"),
             ("medic", "의무병", "treating", "진료"), ("engineer", "정비공", "repairing", "정비"),
             ("courier", "연락원", "delivering", "소식 전달")]
    for i, (name, x, y) in enumerate([("중앙 재가동촌", 0, 0), ("서부 회수촌", -28, 8),
                                      ("동부 중계촌", 24, -22), ("남부 정비촌", 18, 30)]):
        village_id = f"village-{i}"
        admin_name = ["알파", "베타", "감마", "델타"][i]
        villages.append(dict(id=village_id, name=name, center=dict(x=x, y=y), extent=10, watchRadius=16,
                             status="watch", administrator=dict(id=str(100 + i * 5), name=admin_name,
                                                                  active=True, present=True),
                             residents=5, present=5, visitors=0, away=0, inactive=0,
                             monstersInside=0, monstersNearby=0, alertedResidents=0,
                             supplies=18, receivedSupplies=6, sentSupplies=6, supportingGuards=0))
        for j, (role, label, activity, activity_label) in enumerate(roles):
            npc_id = str(100 + i * 5 + j)
            memories = [dict(subjectId="1", witnessId=npc_id, informantId=npc_id, informantName="본인",
                             name="여행자", kind="player", position=dict(x=0, y=1), ageSeconds=3,
                             confidence=0.85, hops=0, visible=False, alive=True)] if i == 0 else []
            npcs.append(dict(id=npc_id, name=admin_name if j == 0 else f"{['A', 'R', 'M', 'T', 'V'][j]}-{i + 1}2",
                             role=role, roleLabel=label, activity=activity, activityLabel=activity_label,
                             homeVillageId=village_id, currentVillageId=village_id,
                             position=dict(x=x + (j - 2) * 2, y=y + math.sin(elapsed / 3 + j) * 2),
                             destination=dict(x=x + 4, y=y + 2), active=True, moving=True, health=None,
                             sightRadius=6, visibleCharacters=0, knownThreats=0, memories=memories,
                             ammunition=18 if role == "guard" else 0, defeatedMonsters=0,
                             cargo=3 if role == "courier" else 0, deliveries=2 if role == "courier" else 0,
                             helpRequests=0, supportVillageId="", lastExchange="샘플 보급 교환"))
    monsters = [dict(id=str(200 + i), activity="wandering", currentVillageId="", health=30, maxHealth=30,
                     position=dict(x=43 * math.cos(i * 1.61), y=44 * math.sin(i * 1.73))) for i in range(80)]
    for monster in monsters:
        p = monster["position"]
        for village in villages:
            c = village["center"]
            if abs(p["x"] - c["x"]) <= 10 and abs(p["y"] - c["y"]) <= 10:
                monster["currentVillageId"] = village["id"]
                village["monstersInside"] += 1
                break
        for village in villages:
            c = village["center"]
            village["monstersNearby"] += int(math.hypot(p["x"] - c["x"], p["y"] - c["y"]) <= 16)
    for village in villages:
        village["status"] = "danger" if village["monstersInside"] else "watch" if village["monstersNearby"] else "quiet"
    return dict(schemaVersion=1, type="world.snapshot", worldId="preview-only", worldName="미리보기 · 샘플 데이터",
                instanceId="fixture-not-a-game", sequence=int(elapsed * 2) + 1, worldRevision=1,
                capturedAtUnixMs=int(time.time() * 1000), worldTimeSeconds=elapsed, simulationState="running",
                capabilities=dict(npcHealth=False, worldTravel=False, readOnly=True),
                map=dict(seed=12345, side=103, halfExtent=51.5, coordinates="world-tile-xy"),
                totals=dict(npcs=20, monsters=80, villages=4, monsterCapacity=80, kills=0, npcsOutside=0,
                            monstersOutside=sum(not m["currentVillageId"] for m in monsters), actors=11804),
                performance=dict(fps=60, frameMs=16.67, drawCalls=34, worldDrawCalls=21, uiDrawCalls=7,
                                 postDrawCalls=6, submittedActors=643, culledBranches=156),
                runtime=dict(focused=False, backgroundSimulation=True),
                player=dict(id="1", position=dict(x=0, y=1), health=100, maxHealth=100, level=1,
                            experience=0, availablePoints=0), villages=villages, npcs=npcs, monsters=monsters)


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        paths = {"/": ("index.html", "text/html"), "/monitor.js": ("monitor.js", "text/javascript"),
                 "/monitor.css": ("monitor.css", "text/css")}
        if self.path == "/api/v1/snapshot":
            body, content_type = json.dumps(snapshot(), ensure_ascii=False).encode("utf-8"), "application/json"
        elif self.path in paths:
            name, content_type = paths[self.path]
            body = (ASSETS / name).read_bytes()
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", content_type + "; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", 18785), Handler)
    timer = threading.Timer(300, server.shutdown)
    timer.daemon = True
    timer.start()
    print("Preview only (no game): http://127.0.0.1:18785/ -- expires in 5 minutes", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        timer.cancel()
        server.server_close()
