/* world.snapshot v1. 외부 라이브러리 없이 로컬 JSON을 읽는 관찰 전용 클라이언트. */
"use strict";

const MonitorModel = (() =>
{
    const finite = value => typeof value === "number" && Number.isFinite(value);
    const point = value => value && finite(value.x) && finite(value.y);
    const identity = value => value && typeof value.id === "string" && value.id.length > 0;
    const uniqueIds = values => values.every(identity) && new Set(values.map(value => value.id)).size === values.length;

    function validate(value)
    {
        if (!value || value.schemaVersion !== 1 || value.type !== "world.snapshot")
        {
            throw new Error("지원하지 않는 JSON 형식입니다. world.snapshot v1이 필요합니다.");
        }
        if (typeof value.worldId !== "string" || !value.worldId || typeof value.instanceId !== "string" || !value.instanceId ||
            !Number.isSafeInteger(value.sequence) || value.sequence < 0 || !Number.isSafeInteger(value.worldRevision) ||
            !finite(value.capturedAtUnixMs) || !finite(value.worldTimeSeconds) ||
            !value.map || !finite(value.map.halfExtent) || value.map.halfExtent <= 0 || !Number.isInteger(value.map.side) ||
            !value.totals || !value.performance || !value.runtime || !value.player || !point(value.player.position) ||
            !Array.isArray(value.villages) || !Array.isArray(value.npcs) || !Array.isArray(value.monsters))
        {
            throw new Error("월드 메시지의 필수 정보가 없거나 올바르지 않습니다.");
        }
        if (!uniqueIds(value.villages) || !uniqueIds(value.npcs) || !uniqueIds(value.monsters) ||
            value.villages.some(v => !point(v.center) || !finite(v.extent) || !v.administrator) ||
            value.npcs.some(n => !point(n.position) || !point(n.destination) || !Array.isArray(n.memories) ||
                n.memories.some(m => !point(m.position) || !finite(m.confidence) || !finite(m.ageSeconds))) ||
            value.monsters.some(m => !point(m.position)))
        {
            throw new Error("캐릭터 또는 마을 정보가 올바르지 않습니다.");
        }
        return value;
    }

    function sameSession(a, b)
    {
        return a && b && a.worldId === b.worldId && a.instanceId === b.instanceId;
    }

    function accept(previous, next)
    {
        validate(next);
        return !sameSession(previous, next) || next.sequence > previous.sequence;
    }

    function filterNpcs(snapshot, villageId, search)
    {
        const query = search.trim().toLocaleLowerCase("ko-KR");
        return snapshot.npcs.filter(n => (!villageId || n.homeVillageId === villageId) &&
            `${n.name} ${n.roleLabel} ${n.activityLabel}`.toLocaleLowerCase("ko-KR").includes(query));
    }

    function changes(previous, next)
    {
        if (!sameSession(previous, next))
        {
            return ["월드 연결 · " + next.worldName];
        }
        if (previous.worldRevision !== next.worldRevision)
        {
            return ["새 월드 상태 · 맵과 캐릭터가 재생성되었습니다."];
        }
        const events = [];
        const oldNpcs = new Map(previous.npcs.map(n => [n.id, n]));
        const newIds = new Set(next.npcs.map(n => n.id));
        for (const npc of next.npcs)
        {
            const old = oldNpcs.get(npc.id);
            if (!old)
            {
                events.push(`${npc.name} · 새 NPC`);
            }
            else if (old.active !== npc.active)
            {
                events.push(`${npc.name} · ${npc.active ? "활성화" : "비활성화"}`);
            }
            else if (old.activity !== npc.activity)
            {
                events.push(`${npc.name} · ${old.activityLabel} → ${npc.activityLabel}`);
            }
        }
        for (const npc of previous.npcs)
        {
            if (!newIds.has(npc.id)) events.push(`${npc.name} · 월드 목록에서 제거됨`);
        }
        if (previous.monsters.length !== next.monsters.length)
        {
            events.push(`살아 있는 몹 ${previous.monsters.length} → ${next.monsters.length}`);
        }
        for (const npc of next.npcs)
        {
            const old = oldNpcs.get(npc.id);
            if (old && (npc.deliveries || 0) > (old.deliveries || 0))
            {
                events.push(`${npc.name} · 마을 간 보급품 전달 완료`);
            }
            if (old && npc.supportVillageId && old.supportVillageId !== npc.supportVillageId)
            {
                const village = next.villages.find(v => v.id === npc.supportVillageId);
                events.push(`${npc.name} · ${village?.name || npc.supportVillageId} 지원 요청 수락`);
            }
        }
        return events;
    }

    // 화면 투영과 독립된 월드 좌표를 동일한 배율로 배치한다.
    function project(position, halfExtent, width, height)
    {
        const scale = (Math.min(width, height) - 64) / (halfExtent * 2);
        return {x: width / 2 + position.x * scale, y: height / 2 + position.y * scale, scale};
    }

    return {validate, sameSession, accept, filterNpcs, changes, project};
})();

if (typeof module !== "undefined" && module.exports)
{
    module.exports = MonitorModel;
}

if (typeof document !== "undefined")
{
    (() =>
    {
        const $ = id => document.getElementById(id);
        const stateNames = {running: "시뮬레이션 진행 중", paused: "게임 일시정지", unfocused: "포커스 이탈 · 정지",
            player_dead: "플레이어 전투 불능", help: "도움말 · 정지", stats: "능력치 창 · 정지", journal: "탐험 일지 · 정지", dialogue: "대화 · 정지"};
        const villageStates = {quiet: ["평온", ""], watch: ["경계", "warn"], danger: ["내부 위협", "danger"], unmanaged: ["관리자 부재", "muted"]};
        let snapshot = null;
        let selectedId = "";
        let lastNewMessage = 0;
        let lastError = "";
        let events = [];
        let stopped = false;
        let controller = null;

        function node(tag, text, className)
        {
            const element = document.createElement(tag);
            if (text !== undefined) element.textContent = text;
            if (className) element.className = className;
            return element;
        }

        const number = (value, digits = 0) => Number.isFinite(value) ? value.toLocaleString("ko-KR", {maximumFractionDigits: digits}) : "—";
        const coords = p => `(${number(p.x, 1)}, ${number(p.y, 1)})`;
        const villageName = id => snapshot.villages.find(v => v.id === id)?.name || "마을 밖";

        function badge(text, kind)
        {
            return node("span", text, "badge " + (kind || ""));
        }

        function updateConnection()
        {
            const stale = !lastNewMessage || performance.now() - lastNewMessage > 4000;
            $("connection").textContent = lastError ? "연결 끊김 · 재시도 중" : stale ? "새 데이터 대기" : "● 실시간 연결";
            $("connection").className = "badge " + (lastError ? "danger" : stale ? "warn" : "");
            if (snapshot)
            {
                $("received").textContent = `수신 후 ${Math.floor((performance.now() - lastNewMessage) / 1000)}초 · 메시지 #${snapshot.sequence}`;
            }
            if (lastError)
            {
                $("message").textContent = `${lastError} 마지막 수신 화면을 유지하며 자동 재연결합니다. 게임 실행 상태와 콘솔의 모니터 주소를 확인하세요.`;
            }
            else if (stale && snapshot)
            {
                $("message").textContent = "새 메시지가 4초 이상 없습니다. 표시된 위치와 수치는 마지막 수신 상태입니다.";
            }
            else if (snapshot?.simulationState === "unfocused")
            {
                $("message").textContent = "게임 창이 비활성이라 NPC도 정지해 있습니다. 게임 창에서 F9를 누른 뒤 이 창으로 돌아오면 계속 관찰할 수 있습니다.";
            }
            else
            {
                $("message").textContent = `F8 모니터 열기 · F9 백그라운드 진행 전환 · 현재 백그라운드 진행 ${snapshot?.runtime.backgroundSimulation ? "켜짐" : "꺼짐"} · Esc는 전체 시뮬레이션을 정지합니다.`;
            }
        }

        function renderVillages()
        {
            const fragment = document.createDocumentFragment();
            for (const village of snapshot.villages)
            {
                const card = node("section", undefined, "village");
                const title = node("div", undefined, "village-title");
                const status = villageStates[village.status] || [village.status, "muted"];
                title.append(node("h4", village.name), badge(...status));
                card.append(title, node("p", `최고관리자 ${village.administrator.name || "없음"} · ${!village.administrator.active ? "비활성" : village.administrator.present ? "마을 체류" : "외출"}`, "village-admin"));
                if (village.mood)
                {
                    card.append(node("p", `마을 분위기 ${village.mood.label} · ${number(village.mood.score)} / 100`, "village-admin"));
                }
                if (village.expedition)
                {
                    const quest = village.expedition;
                    card.append(node("p", `${quest.discovered ? "방문 완료" : "미방문"} · 평판 ${number(quest.reputation)} · ${quest.objective}`, "village-admin"));
                }
                const counts = node("div", undefined, "village-counts");
                for (const [label, value] of [["소속", village.residents], ["체류", village.present], ["방문", village.visitors], ["외출", village.away], ["비활성", village.inactive], ["내부 몹", village.monstersInside], ["주변 몹", village.monstersNearby], ["경계 주민", village.alertedResidents], ["보급품", village.supplies], ["수입", village.receivedSupplies], ["수출", village.sentSupplies], ["지원 배정", village.supportingGuards]])
                {
                    const pair = node("span", label);
                    pair.append(node("b", number(value)));
                    counts.append(pair);
                }
                card.append(counts);
                fragment.append(card);
            }
            $("villages").replaceChildren(fragment);
            const currentFilter = $("village-filter").value;
            const signature = JSON.stringify(snapshot.villages.map(v => [v.id, v.name]));
            if ($("village-filter").dataset.signature !== signature)
            {
                const all = node("option", "모든 소속 마을");
                all.value = "";
                $("village-filter").replaceChildren(all);
                for (const v of snapshot.villages)
                {
                    const option = node("option", v.name);
                    option.value = v.id;
                    $("village-filter").append(option);
                }
                $("village-filter").value = snapshot.villages.some(v => v.id === currentFilter) ? currentFilter : "";
                $("village-filter").dataset.signature = signature;
            }
        }

        function renderNpcs()
        {
            if (!snapshot) return;
            const npcs = MonitorModel.filterNpcs(snapshot, $("village-filter").value, $("search").value);
            $("filtered-count").textContent = `${npcs.length} / ${snapshot.npcs.length}`;
            const fragment = document.createDocumentFragment();
            const focusedNpc = document.activeElement?.dataset.npcId;
            for (const npc of npcs)
            {
                const row = node("tr", undefined, selectedId === npc.id ? "selected" : "");
                const nameCell = node("td");
                const button = node("button", npc.name, "npc-button");
                button.dataset.npcId = npc.id;
                button.setAttribute("aria-pressed", String(selectedId === npc.id));
                nameCell.append(button, node("small", npc.roleLabel));
                const activity = node("td");
                const warning = ["cautious", "retreating", "defending", "attacking"].includes(npc.activity);
                activity.append(badge(npc.active ? npc.activityLabel : "비활성", !npc.active ? "muted" : warning ? "warn" : ""));
                if (Number.isFinite(npc.health)) activity.append(node("small", `체력 ${number(npc.health)} / ${number(npc.maxHealth)}`));
                if (npc.role === "guard") activity.append(node("small", `탄약 ${number(npc.ammunition)} · 처치 ${number(npc.defeatedMonsters)}`));
                if (npc.role === "courier") activity.append(node("small", `보급품 ${number(npc.cargo)} · 배송 ${number(npc.deliveries)}회`));
                const position = node("td", coords(npc.position), "coordinate");
                position.append(node("small", `→ ${coords(npc.destination)} · ${npc.moving ? "이동" : "정지"}`));
                const awareness = node("td", `시야 ${npc.visibleCharacters} · 위협 기억 ${npc.knownThreats}`);
                awareness.append(node("small", `유효 기억 ${npc.memories.length}건`));
                row.append(nameCell, node("td", villageName(npc.homeVillageId)), node("td", villageName(npc.currentVillageId)), activity, position, awareness);
                fragment.append(row);
            }
            if (!npcs.length)
            {
                const cell = node("td", "조건에 맞는 NPC가 없습니다.", "empty");
                cell.colSpan = 6;
                const row = node("tr");
                row.append(cell);
                fragment.append(row);
            }
            $("npc-rows").replaceChildren(fragment);
            if (focusedNpc)
            {
                Array.from($("npc-rows").querySelectorAll("button")).find(b => b.dataset.npcId === focusedNpc)?.focus({preventScroll: true});
            }
        }

        function renderMemories()
        {
            const npc = snapshot?.npcs.find(n => n.id === selectedId);
            if (!npc)
            {
                $("selected-name").textContent = "NPC를 선택하세요";
                $("selected-description").textContent = "이름을 누르면 직접 보거나 전해 들은 정보가 표시됩니다.";
                $("memories").replaceChildren(node("p", "선택한 NPC가 없습니다.", "empty"));
                return;
            }
            $("selected-name").textContent = `${npc.name} · ${npc.roleLabel}`;
            $("selected-description").textContent = `시야 ${npc.sightRadius}타일 · ${npc.activityLabel} · Actor ${npc.id}`;
            if (npc.supportVillageId) $("selected-description").textContent += ` · ${villageName(npc.supportVillageId)} 지원`;
            $("selected-description").textContent += ` · 유효 지원 요청 ${number(npc.helpRequests || 0)}건`;
            if (npc.lastExchange) $("selected-description").textContent += ` · ${npc.lastExchange}`;
            const fragment = document.createDocumentFragment();
            for (const memory of [...npc.memories].sort((a, b) => Number(b.visible) - Number(a.visible) || a.ageSeconds - b.ageSeconds))
            {
                const item = node("div", undefined, "memory");
                const source = memory.visible ? "직접 시야" : memory.hops === 0 ? "과거 목격" : `소문 ${memory.hops}단계 · ${memory.informantName || memory.informantId}`;
                item.append(node("strong", `${memory.name} #${memory.subjectId} · ${source}${memory.alive ? "" : " · 사망 정보"}`));
                item.append(node("p", `관측 ${number(memory.ageSeconds, 1)}초 전 · 신뢰 ${number(memory.confidence * 100)}% · 기억 위치 ${coords(memory.position)} · 최초 목격자 #${memory.witnessId}`));
                fragment.append(item);
            }
            if (!npc.memories.length) fragment.append(node("p", "현재 유효한 기억이 없습니다.", "empty"));
            $("memories").replaceChildren(fragment);
        }

        function renderEvents()
        {
            $("events").replaceChildren(...events.map(event =>
            {
                const item = node("li");
                item.append(node("time", event.time), node("span", event.text));
                return item;
            }));
        }

        function drawMap()
        {
            const canvas = $("map");
            const rect = canvas.getBoundingClientRect();
            const ratio = window.devicePixelRatio || 1;
            const width = Math.round(rect.width), height = Math.round(rect.height);
            if (!width || !height) return;
            canvas.width = Math.round(width * ratio);
            canvas.height = Math.round(height * ratio);
            const ctx = canvas.getContext("2d");
            if (!ctx) return;
            ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
            ctx.fillStyle = "#0d181e";
            ctx.fillRect(0, 0, width, height);
            if (!snapshot)
            {
                ctx.fillStyle = "#90a4ae";
                ctx.font = "13px 'Malgun Gothic', sans-serif";
                ctx.textAlign = "center";
                ctx.fillText("월드 데이터를 기다리고 있습니다.", width / 2, height / 2);
                return;
            }
            const half = snapshot.map.halfExtent;
            const project = p => MonitorModel.project(p, half, width, height);
            const start = project({x: -half, y: -half});
            const end = project({x: half, y: half});
            ctx.strokeStyle = "#20313a";
            ctx.lineWidth = 1;
            for (let i = -Math.floor(half / 10) * 10; i <= half; i += 10)
            {
                const p = project({x: i, y: i});
                ctx.beginPath(); ctx.moveTo(p.x, start.y); ctx.lineTo(p.x, end.y); ctx.stroke();
                ctx.beginPath(); ctx.moveTo(start.x, p.y); ctx.lineTo(end.x, p.y); ctx.stroke();
            }
            ctx.strokeStyle = "#3e5865";
            ctx.strokeRect(start.x, start.y, end.x - start.x, end.y - start.y);
            ctx.font = "10px 'Malgun Gothic', sans-serif";
            for (const v of snapshot.villages)
            {
                const p = project(v.center), extent = v.extent * p.scale;
                ctx.fillStyle = "#29443b66";
                ctx.strokeStyle = v.status === "danger" ? "#da8173" : "#5e8977";
                ctx.fillRect(p.x - extent, p.y - extent, extent * 2, extent * 2);
                ctx.strokeRect(p.x - extent, p.y - extent, extent * 2, extent * 2);
                ctx.fillStyle = "#b8d7c9";
                ctx.fillText(v.name, p.x - extent, p.y - extent - 7);
            }
            function dot(position, radius, color)
            {
                const p = project(position);
                ctx.beginPath(); ctx.arc(p.x, p.y, radius, 0, Math.PI * 2);
                ctx.fillStyle = color; ctx.fill();
            }
            if ($("show-monsters").checked)
            {
                for (const m of snapshot.monsters) dot(m.position, 2.3, "#ef8b7f");
            }
            for (const n of snapshot.npcs) dot(n.position, n.id === selectedId ? 4.5 : 3, n.active ? "#8fdbb9" : "#6c7b83");
            dot(snapshot.player.position, 5, "#78cce0");
            const selected = snapshot.npcs.find(n => n.id === selectedId);
            if (selected)
            {
                const p = project(selected.position), target = project(selected.destination);
                ctx.strokeStyle = "#e8c080";
                ctx.setLineDash([4, 4]);
                ctx.beginPath(); ctx.moveTo(p.x, p.y); ctx.lineTo(target.x, target.y); ctx.stroke();
                ctx.beginPath(); ctx.arc(p.x, p.y, selected.sightRadius * p.scale, 0, Math.PI * 2); ctx.stroke();
                ctx.setLineDash([]);
                ctx.fillStyle = "#e8c080";
                ctx.fillText(selected.name, p.x + 8, p.y - 8);
            }
            ctx.fillStyle = "#718d9b";
            ctx.fillText(`−${number(half, 1)}  /  +${number(half, 1)} 타일`, start.x, height - 11);
        }

        function render()
        {
            $("world-name").textContent = snapshot.worldName;
            $("world-meta").textContent = `${snapshot.map.side} × ${snapshot.map.side} 타일 · 시드 ${snapshot.map.seed} · 월드 시간 ${number(snapshot.worldTimeSeconds, 1)}초`;
            $("simulation").textContent = stateNames[snapshot.simulationState] || snapshot.simulationState;
            $("total-villages").textContent = `${snapshot.villages.filter(v => v.administrator.active).length} / ${snapshot.villages.length}`;
            $("total-npcs").textContent = number(snapshot.npcs.length);
            $("npc-sub").textContent = `마을 밖 ${snapshot.totals.npcsOutside}명 · 비활성 ${snapshot.npcs.filter(n => !n.active).length}명`;
            $("total-monsters").textContent = number(snapshot.monsters.length);
            $("monster-sub").textContent = `최대 ${snapshot.totals.monsterCapacity}마리 · 누적 처치 ${snapshot.totals.kills}`;
            $("performance").textContent = `${number(snapshot.performance.fps, 1)} / ${number(snapshot.performance.drawCalls)}`;
            $("performance-sub").textContent = `${number(snapshot.performance.frameMs, 2)} ms · 월드 ${snapshot.performance.worldDrawCalls} / UI ${snapshot.performance.uiDrawCalls} / 후처리 ${snapshot.performance.postDrawCalls}`;
            $("map-caption").textContent = `액터 ${number(snapshot.totals.actors)} · 제출 ${number(snapshot.performance.submittedActors)}`;
            $("identity").textContent = `world.snapshot / v1 · ${snapshot.worldId} · ${snapshot.instanceId} · 맵 #${snapshot.worldRevision}`;
            const progress = snapshot.player.expedition;
            $("expedition-status").textContent = progress
                ? `회복약 ${number(progress.medicine)} · 부품 ${number(progress.scrap)} · 크레딧 ${number(progress.credits)} · 완료 의뢰 ${number(progress.completedContracts)}/5 · 거점 ${villageName(progress.homeVillageId)} · ${progress.saveSucceeded ? "저장 상태 정상" : "저장 실패"}`
                : "이 스냅샷에는 탐험 기록이 없습니다.";
            $("download").disabled = false;
            renderVillages(); renderNpcs(); renderMemories(); renderEvents(); drawMap(); updateConnection();
        }

        async function poll()
        {
            if (stopped) return;
            controller = new AbortController();
            const timeout = window.setTimeout(() => controller.abort(), 2500);
            try
            {
                const response = await fetch("/api/v1/snapshot", {cache: "no-store", signal: controller.signal});
                if (!response.ok) throw new Error(`수신 실패 (HTTP ${response.status}).`);
                const next = await response.json();
                if (MonitorModel.accept(snapshot, next))
                {
                    const reset = !MonitorModel.sameSession(snapshot, next) || snapshot.worldRevision !== next.worldRevision;
                    if (reset) { events = []; selectedId = ""; }
                    const time = new Date(next.capturedAtUnixMs).toLocaleTimeString("ko-KR", {hour12: false});
                    const newEvents = MonitorModel.changes(snapshot, next).map(text => ({time, text}));
                    events = [...newEvents, ...events].slice(0, 60);
                    snapshot = next;
                    if (!snapshot.npcs.some(n => n.id === selectedId)) selectedId = "";
                    lastNewMessage = performance.now();
                    lastError = "";
                    render();
                }
                else
                {
                    lastError = "";
                }
            }
            catch (error)
            {
                lastError = error.name === "AbortError" ? "응답 시간이 초과되었습니다." : error instanceof TypeError ? "게임 서버에 연결할 수 없습니다." : error.message;
            }
            finally
            {
                window.clearTimeout(timeout);
                updateConnection();
                if (!stopped) window.setTimeout(poll, 500);
            }
        }

        $("npc-rows").addEventListener("click", event =>
        {
            const button = event.target.closest("button[data-npc-id]");
            if (!button) return;
            selectedId = button.dataset.npcId;
            renderNpcs(); renderMemories(); drawMap();
        });
        $("search").addEventListener("input", renderNpcs);
        $("village-filter").addEventListener("change", renderNpcs);
        $("show-monsters").addEventListener("change", drawMap);
        $("popout").addEventListener("click", () => window.open(location.href, "refuge-monitor", "popup,width=1440,height=1000,noopener"));
        $("download").addEventListener("click", () =>
        {
            if (!snapshot) return;
            const url = URL.createObjectURL(new Blob([JSON.stringify(snapshot, null, 2)], {type: "application/json;charset=utf-8"}));
            const link = node("a");
            link.href = url;
            link.download = `world-snapshot-${snapshot.sequence}.json`;
            link.click();
            window.setTimeout(() => URL.revokeObjectURL(url), 1000);
        });
        new ResizeObserver(drawMap).observe($("map"));
        window.setInterval(updateConnection, 1000);
        window.addEventListener("pagehide", () => { stopped = true; controller?.abort(); });
        window.addEventListener("pageshow", event => { if (event.persisted) { stopped = false; poll(); } });
        drawMap();
        poll();
    })();
}
