# 신항 / 살아 있는 도시

[English](#english)

> [!IMPORTANT]
> **클론 후 첫 빌드 전** [EXTRACT-HERE-BEFORE-BUILD.zip](Resource/Runtime/EXTRACT-HERE-BEFORE-BUILD.zip)을 **같은 폴더에** 풀어 주세요. [압축 해제 및 실행 방법](#빌드-및-실행)

신항은 다섯 구역으로 이어진 항구도시를 자유롭게 탐험하는 오픈월드 RPG입니다. 플레이어가 한곳에 머물러도 주민은 출근하고, 배달원은 구역을 오가며 소식을 전합니다. 적대 세력의 순찰대가 마주치면 교전이 벌어지고, 구역전으로 번지면 인근 주민은 대피하고 배달원은 우회로를 찾습니다.

새 게임은 구시가지에서 시작합니다. 도시에는 주민 220명, 세력 NPC 129명, 무소속 깡패 30명까지 총 **379명**이 활동합니다. 깡패들은 구역마다 6명씩 배치된 뒤 각자 구역 경계를 넘어 돌아다닙니다.

- **세력 우호도** — 처음에는 경비대가 우호적이고(+40) 조직은 적대적입니다(−60). 화면 상단의 막대는 다섯 세력과 플레이어의 관계를 보여 줍니다. 현재 구역을 지배하는 세력의 이름은 금색입니다. **J**를 누르면 구역별 지명도와 긴장도도 확인할 수 있습니다.
- **거리에서 벌어지는 싸움** — 깡패와의 싸움을 목격한 지역 지배 세력의 순찰대는 우호도가 +30 이상이면 플레이어를 돕고, −30 이하면 깡패 편에 설 수 있습니다.
- **기본 지급** — 처음부터 모든 무기를 보유합니다. 기존 저장 파일을 불러오면 미보유 무기만 추가되고 기존 무기의 잔탄과 세력 관계는 유지됩니다.

## F1 키로 도시 관찰하기

Python 3.10 이상과 웹 브라우저가 필요합니다. 게임을 실행하고 **F1**을 누르면 [로컬 월드 모니터](http://127.0.0.1:8765/)가 열립니다. 게임이 약 1초마다 도시 상태를 JSON으로 전송합니다.

1. 구역 카드에서 긴장도와 통행 제한을 확인합니다.
2. **상태**에서 **경계 중**을 선택합니다. 행동이 **세력 교전**인 인물의 이름을 눌러 해당 인물의 위치와 교전 상대 ID를 확인합니다.
3. 게임에서 전화 중계기나 검문소 근처로 이동해 **E**를 누르고, 구역 카드의 전화 연결과 배달 통행 제한이 어떻게 바뀌는지 살펴봅니다.

브라우저로 전환하거나 게임 창을 최소화해도 도시는 움직입니다. 일시정지, 대화, 연락처, 일지, 무기 선택 창을 열면 게임 시간이 멈추고 모니터 연결은 유지됩니다. [모니터 설정과 JSON 규격](monitoring/README.md)

## 빌드 및 실행

Windows에서 Visual Studio 2022의 **C++를 사용한 데스크톱 개발** 워크로드(v143, Windows SDK)를 설치하세요. 실행에는 OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.

### 1. 클론 후 게임 리소스 압축 풀기

저장소에는 게임이 읽는 `game-assets.sgr`가 ZIP으로만 들어 있습니다. 첫 빌드 전에 아래 두 방법 중 하나로 압축을 풀어 주세요. MSBuild에도 자동 압축 해제 단계가 있지만, 직접 풀면 빌드 전에 파일 위치를 확인할 수 있습니다.

**파일 탐색기**에서 `Resource\Runtime` 폴더를 열고 `EXTRACT-HERE-BEFORE-BUILD.zip`을 우클릭한 뒤 **모두 압축 풀기**를 선택합니다. 대상 경로 끝에 붙는 `EXTRACT-HERE-BEFORE-BUILD` 폴더 이름을 지워 경로가 `Resource\Runtime`으로 끝나게 합니다. 압축을 푼 뒤 ZIP과 `game-assets.sgr`가 나란히 있어야 합니다.

**PowerShell**을 사용한다면 `SimpleGame.sln`이 있는 저장소 루트에서 실행합니다. 마지막 줄이 `True`이면 파일이 올바른 위치에 있습니다.

```powershell
tar.exe -xf .\Resource\Runtime\EXTRACT-HERE-BEFORE-BUILD.zip -C .\Resource\Runtime
Test-Path -LiteralPath .\Resource\Runtime\game-assets.sgr -PathType Leaf
```

### 2. x64로 빌드하고 실행하기

Visual Studio 2022용 Developer PowerShell을 열고 저장소 루트에서 실행하세요. Release 빌드는 빌드 명령과 실행 경로의 `Debug`를 `Release`로 바꾸면 됩니다.

```powershell
msbuild SimpleGame.sln /p:Configuration=Debug /p:Platform=x64
cd SimpleGame
..\x64\Debug\SimpleGame.exe
```

## 조작키

| 키 | 동작 |
| --- | --- |
| WASD / 왼쪽 Shift / Space | 이동 / 달리기 / 회피 |
| 마우스 왼쪽 / 오른쪽 / 휠 | 공격 / 조준 / 확대·축소 |
| E / 숫자키 | 대화·상호작용 / 대화 선택지 선택 |
| 1–6 / Tab | 무기 장착 / 짧게 눌러 직전 무기, 길게 눌러 무기 선택 창 열기 |
| R / F / Q / G | 재장전 / 비살상 타격·결박 / 구급상자 사용 / G를 누른 채 겨냥, 떼면 캔 던지기 (Esc 취소) |
| C / J / M | 현재 구역의 지배 세력과 휴전 협상 / 구역 현황과 세력 관계 / 미니맵 전환 |
| F1 | 기본 브라우저에서 월드 모니터 열기 |
| 정류장에서 E | 1로 15분, 2로 1시간 대기. 대기 중 E 또는 Esc로 중단 |
| 부상 중 Enter | 치료 후 구시가지로 복귀. 부상 중에도 도시는 움직이며 치료에 게임 시간 10분 추가 |
| V | 스쿠터 타기·내리기. 운전 중 WASD로 조향·가속, Space로 제동 |
| Esc | 일시 정지. 정지 중 S로 저장, L로 불러오기, N으로 새 게임 |

위 실행 방법을 따르면 저장 파일은 `SimpleGame/story-world.sav`입니다. 다시 저장하면 같은 파일을 덮어씁니다.

---

<a id="english"></a>

# Sinhang / Living City

> [!IMPORTANT]
> **Before your first build**, extract [EXTRACT-HERE-BEFORE-BUILD.zip](Resource/Runtime/EXTRACT-HERE-BEFORE-BUILD.zip) **in place**. See [Build and run](#build-and-run).

Sinhang is an open-world RPG set in a port city with five connected districts. Even when you stand still, residents go to work, couriers carry news, and rival patrols clash. When fighting escalates into a district war, nearby residents seek shelter and couriers look for alternate routes.

You start in Old Town. The city has **379 NPCs**, including 220 residents, 129 faction members and 30 unaffiliated street thugs. Six thugs start in each district and roam independently across district boundaries.

- **Faction standings** — Security starts friendly (+40) and the Organization starts hostile (−60). The bars at the top of the screen show your standing with all five factions. The faction controlling your district appears in gold. Press **J** to check notoriety and local tension.
- **Street fights** — If a patrol from the ruling faction sees you fighting a thug, it may help you at +30 or higher or side with the thug at −30 or lower.
- **Starting equipment** — You start with all weapons. Loading an older save adds any missing weapons and preserves your existing ammo and faction standings.

## Watch the city with F1

The monitor requires Python 3.10 or later and a web browser. Start the game and press **F1** to open the [local dashboard](http://127.0.0.1:8765/). The game sends a JSON snapshot about once a second.

1. Check district cards for tension and travel restrictions.
2. Filter for alerted characters and select a combatant to see their position and their opponent’s ID.
3. Press **E** near a phone relay or checkpoint in the game. Check the district card for changes to phone connectivity and courier access.

The simulation continues while you use the browser or minimize the game. Pausing or opening dialogue, contacts, the journal, or the weapon wheel stops game time while the monitor stays connected. [Monitor settings and JSON schema in Korean](monitoring/README.md)

## Build and run

On Windows, install Visual Studio 2022 with **Desktop development with C++**, the v143 toolset, and the Windows SDK. The game requires an OpenGL 3.3 graphics driver.

### 1. Extract the game assets after cloning

The repository ships `game-assets.sgr` inside a ZIP. Use either method below before your first build. MSBuild also attempts automatic extraction, but extracting first lets you verify the location.

**File Explorer** — Open `Resource\Runtime`, right-click `EXTRACT-HERE-BEFORE-BUILD.zip`, and choose **Extract All**. Remove the final `EXTRACT-HERE-BEFORE-BUILD` folder name from the suggested destination so it ends in `Resource\Runtime`. The ZIP and `game-assets.sgr` should appear side by side.

**PowerShell** — From the repository root containing `SimpleGame.sln`, run the following commands. The last line should return `True`.

```powershell
tar.exe -xf .\Resource\Runtime\EXTRACT-HERE-BEFORE-BUILD.zip -C .\Resource\Runtime
Test-Path -LiteralPath .\Resource\Runtime\game-assets.sgr -PathType Leaf
```

### 2. Build and run on x64

Open Developer PowerShell for Visual Studio 2022 at the repository root. For a Release build, replace `Debug` with `Release` in the build command and executable path.

```powershell
msbuild SimpleGame.sln /p:Configuration=Debug /p:Platform=x64
cd SimpleGame
..\x64\Debug\SimpleGame.exe
```

## Controls

| Key | Action |
| --- | --- |
| WASD / Left Shift / Space | Move / run / dodge |
| Left mouse / right mouse / wheel | Attack / aim / zoom |
| E / number keys | Talk or interact / select a dialogue option |
| 1–6 / Tab | Equip a weapon / tap for the previous weapon, hold for the weapon wheel |
| R / F / Q / G | Reload / strike or restrain / use a medkit / hold G to aim a can, release to throw (Esc cancels) |
| C / J / M | Call the local faction for a truce / view districts and faction relations / cycle minimap views |
| F1 | Open the world monitor in your default browser |
| E at a bus stop | Press 1 to wait 15 minutes or 2 to wait an hour. Press E or Esc to stop waiting |
| Enter while injured | Return to Old Town after treatment. The city keeps running while you wait, and treatment takes another 10 in-game minutes |
| V | Mount or dismount the scooter. While riding, use WASD to steer and accelerate, Space to brake |
| Esc | Pause. While paused, S saves, L loads, and N starts a new game |

With the launch commands above, the game saves to `SimpleGame/story-world.sav`. Each save replaces the previous one.
