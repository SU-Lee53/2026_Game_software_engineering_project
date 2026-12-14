"use strict";

(() => {
	const $ = (id) => document.getElementById(id);
	const labels = {
		duty: { roaming: "자유 배회", street_patrol: "가로 순찰", facility_guard: "시설 경비", maintenance: "시설 정비", logistics: "보급·운반", civilian: "주민 생활", story: "퀘스트 인물" },
		kind: { npc: "주민 NPC", mob: "전투 NPC" },
		mood: { calm: "평온", tense: "긴장", fearful: "공포", isolated: "통신 두절", welcoming: "우호" },
		routine: { home: "집에서 휴식", working: "근무", errand: "장보기·용무", socializing: "이웃 방문·휴식", guard_post: "초소 근무", local_patrol: "담당 구역 순찰", courier: "배송·보급", sheltering: "대피", work: "근무", visit: "방문", patrol: "순찰", hide_bag: "가방 은닉", recover_bag: "가방 회수", search: "수색", flee: "대피", return: "복귀", support: "지원", retreat: "후퇴", pursue: "추적" },
		status: { active: "활동 중", inactive: "비활동", down: "쓰러짐", detained: "구금", departed: "이탈" },
		village: { normal: "정상", caution: "주의", danger: "위험" },
		alert: { routine: "평상", suspicious: "의심", hostile: "적대", searching: "수색", surrendered: "항복", down: "쓰러짐", calling_support: "지원 요청", retreating: "후퇴" },
		task: { work: "일하는 중", visit: "방문", patrol: "순찰", hide_bag: "가방 은닉", recover_bag: "가방 회수", search: "수색", flee: "도주", return: "복귀", support: "지원", retreat: "후퇴", pursue: "추적" },
		faction: { unaffiliated: "무소속", residents: "주민", security: "경비대", organization: "조직", smugglers: "밀수단", rangers: "수비대", union: "협동조합" },
		role: { street_thug: "거리의 깡패", mechanic: "정비공", shopkeeper: "상점 주인", fisherman: "어부", representative: "대표", resident: "주민", debtor: "채무자", gate_guard: "입구 경비", pump_guard: "펌프 경비", trail_guard: "샛길 경비", security_chief: "경비 대장", roving_guard: "순회 경비", gang_collector: "조직 수금원", gang_lookout: "조직 망꾼", warehouse_enforcer: "창고 행동대원", warehouse_runner: "창고 운반책" },
		relations: { karma: "카르마", organization: "조직", residents: "주민", security: "경비대", police: "경찰", smugglers: "밀수단", rangers: "수비대", union: "협동조합" }
	};
	const state = {
		worlds: [],
		staleAfter: 5,
		receivedAt: performance.now(),
		error: "",
		hasSucceeded: false,
		loading: false,
		timer: null,
		selectedEntity: "",
		healthSignature: ""
	};
	const filters = { world: $("world-filter"), village: $("village-filter"), kind: $("kind-filter"), status: $("state-filter"), search: $("search-input") };
	const numberFormatter = new Intl.NumberFormat("ko-KR", { maximumFractionDigits: 1 });
	const display = (value) => value === null || value === undefined || value === "" ? "—" : String(value);
	const number = (value) => typeof value === "number" && Number.isFinite(value) ? value : 0;
	const format = (value) => numberFormatter.format(number(value));
	const translated = (group, value) => Object.prototype.hasOwnProperty.call(labels[group], value) ? labels[group][value] : display(value);
	const worldId = (world) => String(world.snapshot.world.id);
	const worldName = (world) => display(world.snapshot.world.name);
	const entityKey = (world, entity) => JSON.stringify([worldId(world), String(entity.id)]);
	const villageKey = (world, villageId) => JSON.stringify([worldId(world), String(villageId)]);
	const counts = (source, key) => number(source && source[key]);

	function node(tag, className, text)
	{
		const element = document.createElement(tag);
		if (className) element.className = className;
		if (text !== undefined) element.textContent = text;
		return element;
	}

	function age(world)
	{
		return Math.max(0, number(world.age_seconds)) + Math.max(0, performance.now() - state.receivedAt) / 1000;
	}

	function isLive(world)
	{
		return state.hasSucceeded && !state.error && world.connection !== "stale" && age(world) <= state.staleAfter;
	}

	function connectionLabel(world)
	{
		return state.error ? "서버 연결 끊김" : isLive(world) ? "실시간" : "수신 지연";
	}

	function ageLabel(seconds)
	{
		if (seconds < 1) return "방금 전";
		if (seconds < 60) return Math.floor(seconds) + "초 전";
		if (seconds < 3600) return Math.floor(seconds / 60) + "분 전";
		return Math.floor(seconds / 3600) + "시간 전";
	}

	function entityStatus(entity)
	{
		if (entity.departed) return "departed";
		if (entity.detained) return "detained";
		if (number(entity.health) <= 0 || entity.alert === "down") return "down";
		return entity.active ? "active" : "inactive";
	}

	function isAlerted(entity)
	{
		return entityStatus(entity) === "active" && (Boolean(entity.faction_target) || ["suspicious", "hostile", "searching", "calling_support", "retreating"].includes(entity.alert) || entity.task === "flee");
	}

	function activity(entity)
	{
		return entity.faction_target ? "세력 교전" : translated("task", entity.task);
	}

	function alertLabel(entity)
	{
		return entity.faction_target ? "교전 중" : translated("alert", entity.alert);
	}

	function matchesState(entity, status)
	{
		switch (status)
		{
			case "active": return entity.active === true;
			case "inactive": return entity.active !== true;
			case "down": return number(entity.health) <= 0 || entity.alert === "down";
			case "detained": return entity.detained === true;
			case "departed": return entity.departed === true;
			case "alerted": return isAlerted(entity);
			default: return true;
		}
	}

	function position(value)
	{
		return value && typeof value.x === "number" && typeof value.y === "number" ? format(value.x) + ", " + format(value.y) : "—";
	}

	function selectedWorlds()
	{
		return state.worlds.filter((world) => !filters.world.value || worldId(world) === filters.world.value);
	}

	function villageName(world, id)
	{
		const village = world.villages.find((item) => String(item.id) === String(id));
		return village ? display(village.name) : display(id);
	}

	function setOptions(select, options)
	{
		const signature = JSON.stringify(options);
		if (select.dataset.options === signature) return;
		const previous = select.value;
		select.replaceChildren(...options.map(([value, title]) => {
			const option = node("option", "", title);
			option.value = value;
			return option;
		}));
		if (options.some(([value]) => value === previous)) select.value = previous;
		select.dataset.options = signature;
	}

	function updateOptions()
	{
		setOptions(filters.world, [["", "전체 월드"], ...state.worlds.map((world) => [worldId(world), worldName(world) + " · " + worldId(world)])]);
		const options = [["", "전체 구역"]];
		for (const world of selectedWorlds())
		{
			for (const village of world.villages)
			{
				options.push([villageKey(world, village.id), worldName(world) + " / " + display(village.name)]);
			}
		}
		setOptions(filters.village, options);
	}

	function renderHealth()
	{
		const liveCount = state.worlds.filter(isLive).length;
		const staleCount = state.worlds.length - liveCount;
		const status = $("connection-status");
		status.className = "connection " + (state.error ? "offline" : liveCount ? "live" : "waiting");
		status.textContent = state.error ? "서버 연결 끊김" : !state.hasSucceeded ? "서버 연결 중" : !state.worlds.length ? "서버 연결됨 · 메시지 대기" : liveCount ? "실시간 " + liveCount + "개 월드" + (staleCount ? " · 수신 지연 " + staleCount : "") : "모든 월드 수신 지연";
		$("last-received").textContent = state.worlds.length ? "최근 월드 메시지 " + ageLabel(Math.min(...state.worlds.map(age))) : "JSON 수신을 기다립니다";
		const notice = $("notice");
		notice.hidden = !state.error && !staleCount;
		notice.className = "notice" + (state.error ? " error" : "");
		if (state.error)
		{
			notice.textContent = state.error + " 마지막 수신 데이터는 관측 기록으로 유지하며 실시간 집계에서는 제외합니다. 서버 실행 상태를 확인하세요. 자동으로 다시 연결합니다.";
		}
		else if (staleCount)
		{
			notice.textContent = staleCount + "개 월드에서 " + format(state.staleAfter) + "초 이내의 최신 메시지를 받지 못했습니다. 해당 월드는 마지막 관측값을 표시하며 상단 실시간 집계에서 제외합니다.";
		}
	}

	function renderMetrics()
	{
		const worlds = selectedWorlds();
		const live = worlds.filter(isLive);
		const sum = (key) => live.reduce((total, world) => total + counts(world.counts, key), 0);
		$("metric-worlds").textContent = format(live.length);
		$("metric-worlds-detail").textContent = "알려진 월드 " + format(worlds.length) + " · 수신 지연 " + format(worlds.length - live.length);
		$("metric-npcs").textContent = format(sum("npc_active"));
		$("metric-npcs-detail").textContent = "실시간 월드의 등록 NPC " + format(sum("npc_total"));
		$("metric-mobs").textContent = format(sum("mob_active"));
		$("metric-mobs-detail").textContent = "실시간 월드의 등록 몹 " + format(sum("mob_total"));
		$("metric-alerts").textContent = format(sum("alerted"));
		$("metric-alerts-detail").textContent = "쓰러짐 " + format(sum("down")) + " · 구금 " + format(sum("detained")) + " · 이탈 " + format(sum("departed"));
	}

	function renderVillages()
	{
		const grid = $("village-grid");
		const cards = [];
		for (const world of selectedWorlds())
		{
			for (const village of world.villages)
			{
				if (filters.village.value && filters.village.value !== villageKey(world, village.id)) continue;
				const live = isLive(world);
				const card = node("article", "village-card" + (live ? "" : " is-stale"));
				const header = node("div", "card-heading");
				const title = node("div");
				title.append(node("p", "world-label", worldName(world)), node("h3", "", display(village.name)));
				header.append(title, node("span", "badge " + (live ? village.status : "stale"), live ? translated("village", village.status) : connectionLabel(world)));
				const countRow = node("div", "card-counts");
				for (const [kind, label] of [["npc", "주민"], ["mob", "전투 NPC"]])
				{
					const block = node("div");
					const value = node("div", "card-count-value", format(counts(village.counts, kind + "_active")));
					value.append(node("span", "", "/ 등록 " + format(counts(village.counts, kind + "_total"))));
					block.append(node("div", "card-count-label", (live ? "활동 " : "마지막 활동 ") + label), value);
					countRow.append(block);
				}
				const bottom = node("div", "card-bottom");
				bottom.append(node("span", "", "경계 " + format(counts(village.counts, "alerted")) + " · 쓰러짐 " + format(counts(village.counts, "down")) + " · 구금 " + format(counts(village.counts, "detained"))), node("span", "", live ? "이탈 " + format(counts(village.counts, "departed")) : "마지막 상태: " + translated("village", village.status)));
				card.append(header, countRow, bottom);
				if (["district", "village"].includes(village.area_kind))
				{
					card.append(node("p", "world-meta", "지배 세력: " + translated("faction", village.ruler) + " · 거주 등록 " + format(village.registered_residents) + "명"));
					if (typeof village.building_count === "number") card.append(node("p", "world-meta", "건물 " + format(village.building_count) + "동 · 경계 혼합 용도 " + format(village.mixed_use_buildings) + "동"));
					if (village.landmark) card.append(node("p", "world-meta", "랜드마크: " + display(village.landmark)));
					const yardUnits = world.snapshot.entities.filter((entity) => entity.field_unit && entity.village_id === village.id);
					const yardActive = yardUnits.filter((entity) => entityStatus(entity) === "active").length;
					card.append(node("p", "world-meta", "구역 근무 병력 " + format(yardActive) + "/" + format(yardUnits.length) + "명"));
					card.append(node("p", "world-meta", "분위기: " + translated("mood", village.mood) + " · 긴장도 " + format(village.tension) + "/100"));
					if (typeof village.notoriety === "number")
					{
						card.append(node("p", "world-meta", "지배 세력에 대한 내 지명도 " + format(village.notoriety) + "/5"));
					}
					if (village.conflict_rival || village.at_war)
					{
						const conflict = village.at_war ? "구역전" : "충돌";
						const rival = village.conflict_rival ? " 상대 " + translated("faction", village.conflict_rival) : "";
						const center = village.conflict_center ? " · 중심 " + position(village.conflict_center) : "";
						card.append(node("p", "world-meta", conflict + rival + center));
					}
					card.append(node("p", "world-meta", "전화 " + (village.phone_enabled ? "연결" : "차단") + " · 배달 통행 제한 " + format(village.closed_roads) + "/" + format(village.roads)));
					if (typeof village.closed_checkpoints === "number" && village.closed_roads > 0)
					{
						card.append(node("p", "world-meta", "검문소 폐쇄 " + format(village.closed_checkpoints) + " · 구역전으로 추가 제한 " + format(village.closed_roads - village.closed_checkpoints)));
					}
					card.append(node("p", "world-meta", "알려진 소문 " + format(village.rumor_count) + "종 · 이동 전파 " + format(village.travel_reports) + "회 · 전화 전파 " + format(village.phone_reports) + "회"));
				}
				else if (village.area_kind === "wilderness")
				{
					const units = world.snapshot.entities.filter((entity) => entity.field_unit && entity.village_id === village.id);
					const active = units.filter((entity) => entityStatus(entity) === "active").length;
					const generations = units.reduce((sum, entity) => sum + number(entity.generation), 0);
					card.append(node("p", "world-meta", "야외 순찰대 " + format(active) + "/" + format(units.length) + "명 · 재생성 누계 " + format(generations) + "회"));
				}
				cards.push(card);
			}
		}
		grid.replaceChildren(...cards);
		if (!cards.length) grid.append(node("p", "placeholder", state.worlds.length ? "선택한 월드에 등록된 구역이 없습니다." : "월드 메시지를 받으면 구역 현황이 표시됩니다."));
	}

	function filteredEntities()
	{
		const query = filters.search.value.trim().toLocaleLowerCase("ko-KR");
		const result = [];
		for (const world of selectedWorlds())
		{
			for (const entity of world.snapshot.entities)
			{
				if (filters.village.value && filters.village.value !== villageKey(world, entity.village_id)) continue;
				if (filters.kind.value && filters.kind.value !== entity.kind) continue;
				if (!matchesState(entity, filters.status.value)) continue;
				const searchText = [entity.name, entity.id, entity.role, entity.faction, entity.task, translated("role", entity.role), translated("faction", entity.faction), activity(entity), entity.faction_target || ""].map(display).join(" ").toLocaleLowerCase("ko-KR");
				if (query && !searchText.includes(query)) continue;
				result.push({ world, entity });
			}
		}
		return result;
	}

	function renderEntities()
	{
		const entries = filteredEntities();
		const body = $("entity-table-body");
		const focusedKey = document.activeElement && document.activeElement.dataset.entityKey;
		let restoreFocus = null;
		const rows = entries.map(({ world, entity }) => {
			const key = entityKey(world, entity);
			const status = entityStatus(entity);
			const row = node("tr", (isLive(world) ? "" : "is-stale ") + (key === state.selectedEntity ? "selected" : ""));
			const nameCell = node("td");
			const nameButton = node("button", "entity-button", display(entity.name));
			nameButton.type = "button";
			nameButton.dataset.entityKey = key;
			nameButton.setAttribute("aria-pressed", String(key === state.selectedEntity));
			nameButton.setAttribute("aria-label", display(entity.name) + " 상세 보기 · " + worldName(world));
			nameButton.addEventListener("click", () => { state.selectedEntity = key; renderEntities(); renderDetail(); });
			if (focusedKey === key) restoreFocus = nameButton;
			nameCell.append(nameButton, node("span", "cell-secondary", display(entity.id)));
			const kindCell = node("td");
			kindCell.append(node("span", "badge kind-badge " + (entity.kind === "mob" ? "mob" : ""), translated("kind", entity.kind)));
			const locationCell = node("td", "", worldName(world));
			locationCell.append(node("span", "cell-secondary", villageName(world, entity.village_id)));
			if (!isLive(world)) locationCell.append(node("span", "cell-secondary stale", connectionLabel(world) + " · 마지막 관측값"));
			const statusCell = node("td");
			statusCell.append(node("span", "badge " + (status === "active" ? "normal" : status === "down" ? "danger" : "caution"), translated("status", status)));
			const healthCell = node("td", "health-cell", format(entity.health) + " / " + format(entity.max_health));
			const track = node("div", "health-track");
			const ratio = number(entity.max_health) > 0 ? Math.max(0, Math.min(1, number(entity.health) / entity.max_health)) : 0;
			const fill = node("span", "health-fill" + (ratio < .3 ? " low" : ""));
			fill.style.width = (ratio * 100) + "%";
			track.setAttribute("aria-hidden", "true");
			track.append(fill);
			healthCell.append(track);
			row.append(nameCell, kindCell, locationCell, statusCell, healthCell, node("td", "", activity(entity)), node("td", isAlerted(entity) ? "caution" : "muted", alertLabel(entity)), node("td", "", translated("faction", entity.faction)), node("td", "", position(entity.position)));
			return row;
		});
		body.replaceChildren(...rows);
		if (restoreFocus) restoreFocus.focus({ preventScroll: true });
		$("entity-count").textContent = format(entries.length);
		$("table-empty").hidden = entries.length > 0;
		$("table-empty").textContent = state.worlds.length ? "현재 필터에 해당하는 개체가 없습니다." : "아직 수신한 개체가 없습니다.";
	}

	function renderDetail()
	{
		const panel = $("entity-detail");
		let selected = null;
		for (const world of state.worlds)
		{
			const entity = world.snapshot.entities.find((item) => entityKey(world, item) === state.selectedEntity);
			if (entity) { selected = { world, entity }; break; }
		}
		const heading = node("h3", "", selected ? display(selected.entity.name) : "개체 상세");
		heading.id = "detail-title";
		panel.replaceChildren(node("p", "eyebrow", "ENTITY DETAIL"), heading);
		if (!selected)
		{
			panel.append(node("p", "muted", state.selectedEntity ? "선택한 개체가 최신 메시지에 없습니다. 목록에서 다른 개체를 선택하세요." : "목록에서 이름을 선택해 상태, 목적지와 관계 정보를 확인하세요."));
			return;
		}
		const { world, entity } = selected;
		panel.append(node("p", "detail-id", display(entity.id)), node("span", "badge " + (isLive(world) ? "normal" : "stale"), connectionLabel(world)));
		const detail = node("dl", "detail-list");
		const pairs = [
			["월드", worldName(world)], ["월드 ID", worldId(world)], ["구역", villageName(world, entity.village_id)],
			["종류", translated("kind", entity.kind)], ["역할", translated("role", entity.role)], ["소속", translated("faction", entity.faction)],
			["상태", translated("status", entityStatus(entity))], ["체력", format(entity.health) + " / " + format(entity.max_health)],
			["행동", activity(entity)], ...(entity.faction_target ? [["교전 대상", entity.faction_target]] : []), ["경계", alertLabel(entity)], ["현재 위치", position(entity.position)], ["목적지", position(entity.destination)],
			["호감도", display(entity.affinity)], ["신뢰도", display(entity.trust)], ["구금", entity.detained ? "예" : "아니요"], ["이탈", entity.departed ? "예" : "아니요"],
			["소속 구역", entity.home_village_id ? villageName(world, entity.home_village_id) : "—"], ["전달자", entity.courier ? "예" : "아니요"],
			["재생성 횟수", format(entity.generation)], ["재생성 대기", format(entity.respawn_seconds) + "초"],
			["담당 임무", entity.duty ? translated("duty", entity.duty) : "—"],
			["생활 루틴", entity.routine ? translated("routine", entity.routine) : "—"],
			["루틴 상태", typeof entity.activity_arrived === "boolean" ? entity.activity_arrived ? "도착·체류 중" : "목적지로 이동 중" : "—"],
			["남은 체류 시간", typeof entity.routine_wait_seconds === "number" ? format(entity.routine_wait_seconds) + "초" : "—"],
			["집·초소 위치", entity.home_position ? position(entity.home_position) : "—"], ["일터 위치", entity.work_position ? position(entity.work_position) : "—"],
			["메시지", "#" + display(world.snapshot.sequence)], ["최근 수신", ageLabel(age(world))]
		];
		for (const [label, value] of pairs)
		{
			const pair = node("div", "detail-pair");
			pair.append(node("dt", "", label), node("dd", "", value));
			detail.append(pair);
		}
		panel.append(detail);
	}

	function simulationTime(simulation)
	{
		if (!simulation || typeof simulation.minutes_of_day !== "number") return "게임 시간 —";
		const total = ((Math.floor(simulation.minutes_of_day) % 1440) + 1440) % 1440;
		return "게임 시간 " + String(Math.floor(total / 60)).padStart(2, "0") + ":" + String(total % 60).padStart(2, "0") + (simulation.paused ? " · 일시정지" : " · 진행 중");
	}

	function renderFeed()
	{
		const cards = selectedWorlds().map((world) => {
			const card = node("article", "world-card" + (isLive(world) ? "" : " is-stale"));
			const header = node("div", "card-heading");
			header.append(node("h3", "", worldName(world)), node("span", "badge " + (isLive(world) ? "normal" : "stale"), connectionLabel(world)));
			card.append(header, node("p", "world-meta", simulationTime(world.snapshot.simulation)), node("p", "world-meta", "월드 " + worldId(world) + " · 메시지 #" + display(world.snapshot.sequence) + " · 수신 " + ageLabel(age(world))));
			const relations = node("div", "relation-list");
			for (const [key, value] of Object.entries(world.snapshot.relations || {}))
			{
				const item = node("span", "relation-item", translated("relations", key));
				item.append(node("strong", "", display(value)));
				relations.append(item);
			}
			if (relations.childElementCount) card.append(relations);
			if (Array.isArray(world.snapshot.faction_relations))
			{
				const treaties = node("div", "relation-list");
				for (const relation of world.snapshot.faction_relations)
				{
					const value = number(relation.value);
					const item = node("span", "relation-item", translated("faction", relation.from) + " ↔ " + translated("faction", relation.to));
					item.append(node("strong", value >= 30 ? "normal" : value <= -30 ? "danger" : "muted", (value >= 30 ? "동맹 " : value <= -30 ? "적대 " : "중립 ") + format(value)));
					treaties.append(item);
				}
				card.append(node("p", "world-meta", "세력 간 관계"), treaties);
			}
			const news = Array.isArray(world.snapshot.news) ? world.snapshot.news : [];
			if (news.length)
			{
				const list = node("ul", "news-list");
				for (const item of news) list.append(node("li", "", display(item)));
				card.append(list);
			}
			else card.append(node("p", "feed-empty", "아직 전달된 최근 소식이 없습니다."));
			return card;
		});
		$("world-feed").replaceChildren(...cards);
		if (!cards.length) $("world-feed").append(node("p", "placeholder", "수신한 월드의 관계 수치와 최근 소식이 이곳에 표시됩니다."));
	}

	function render()
	{
		updateOptions();
		renderHealth();
		renderMetrics();
		renderVillages();
		renderEntities();
		renderDetail();
		renderFeed();
		$("empty-state").hidden = state.worlds.length > 0;
		$("empty-title").textContent = state.error ? "모니터 서버에 연결할 수 없습니다" : "첫 번째 월드 메시지를 기다립니다";
		$("empty-description").textContent = state.error ? "프로젝트 폴더에서 다음 명령으로 서버를 실행하고 서버가 안내하는 로컬 주소를 여세요." : "모니터 서버를 실행한 뒤 게임을 시작하면 이곳에 현재 상태가 표시됩니다.";
		state.healthSignature = healthSignature();
	}

	function healthSignature()
	{
		return JSON.stringify([state.error, ...state.worlds.map((world) => isLive(world))]);
	}

	function validatePayload(payload)
	{
		if (!payload || !Array.isArray(payload.worlds) || typeof payload.stale_after_seconds !== "number" || !Number.isFinite(payload.stale_after_seconds) || payload.stale_after_seconds <= 0) throw new Error("모니터 서버의 응답 형식이 올바르지 않습니다.");
		for (const world of payload.worlds)
		{
			if (!world || !world.snapshot || !world.snapshot.world || typeof world.snapshot.world.id !== "string" || !Array.isArray(world.snapshot.entities) || !Array.isArray(world.villages) || typeof world.age_seconds !== "number" || !Number.isFinite(world.age_seconds) || !["live", "stale"].includes(world.connection)) throw new Error("모니터 서버의 월드 데이터 형식이 올바르지 않습니다.");
		}
	}

	async function refresh()
	{
		if (state.loading) return;
		clearTimeout(state.timer);
		state.loading = true;
		$("refresh-button").disabled = true;
		const requestStartedAt = performance.now();
		const controller = new AbortController();
		const timeout = setTimeout(() => controller.abort(), 5000);
		try
		{
			if (location.protocol === "file:") throw new Error("HTML 파일을 직접 열어서는 메시지를 받을 수 없습니다. 모니터 서버의 로컬 주소를 이용하세요.");
			const response = await fetch("/api/state", { cache: "no-store", signal: controller.signal, headers: { Accept: "application/json" } });
			if (!response.ok) throw new Error("모니터 서버 응답 오류 (HTTP " + response.status + ").");
			const payload = await response.json();
			validatePayload(payload);
			state.worlds = payload.worlds;
			state.staleAfter = payload.stale_after_seconds;
			state.receivedAt = requestStartedAt;
			state.hasSucceeded = true;
			state.error = "";
		}
		catch (error)
		{
			state.error = error.name === "AbortError" ? "모니터 서버 응답 시간이 초과되었습니다." : error instanceof TypeError ? "모니터 서버에 연결할 수 없습니다." : error instanceof SyntaxError ? "모니터 서버에서 올바른 JSON 응답을 받지 못했습니다." : error.message || "모니터 서버 연결 오류가 발생했습니다.";
		}
		finally
		{
			clearTimeout(timeout);
			state.loading = false;
			$("refresh-button").disabled = false;
			render();
			state.timer = setTimeout(refresh, 1000);
		}
	}

	for (const select of [filters.world, filters.village, filters.kind, filters.status]) select.addEventListener("change", render);
	filters.search.addEventListener("input", render);
	$("refresh-button").addEventListener("click", refresh);
	$("reset-filters").addEventListener("click", () => {
		for (const filter of Object.values(filters)) filter.value = "";
		render();
	});
	setInterval(() => {
		if (healthSignature() !== state.healthSignature) render();
		else renderHealth();
	}, 500);
	render();
	refresh();
})();
