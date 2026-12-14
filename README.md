# 신항 / 살아 있는 도시

[English](#english)

신항은 다섯 구역으로 이어진 항구도시를 자유롭게 탐험하는 오픈월드 RPG입니다. 플레이어가 한곳에 머물러도 주민은 출근하고, 배달원은 구역을 오가며 소식을 전합니다. 적대 세력의 순찰대가 마주치면 교전이 벌어지고, 구역전으로 번지면 인근 주민은 대피하고 배달원은 우회로를 찾습니다.

새 게임에서는 주민 220명과 세력 NPC 129명, 총 349명이 활동합니다. 구시가지에서 출발해 순찰대와 휴전을 협상하거나 세력 간 동맹을 주선해 보세요. **J**를 누르면 구역별 우호도와 지명도, 긴장도를 확인할 수 있습니다.

## F1 키로 도시 관찰하기

Python 3.10 이상과 웹 브라우저가 필요합니다. 게임을 실행하고 **F1**을 누르면 [로컬 월드 모니터](http://127.0.0.1:8765/)가 열립니다. 게임이 약 1초마다 도시 상태를 JSON으로 전송합니다.

1. 구역 카드에서 긴장도와 통행 제한을 확인합니다.
2. **상태**에서 **경계 중**을 선택합니다. 행동이 **세력 교전**인 인물의 이름을 눌러 해당 인물의 위치와 교전 상대 ID를 확인합니다.
3. 게임에서 전화 중계기나 검문소 근처로 이동해 **E**를 누르고, 구역 카드의 전화 연결과 배달 통행 제한이 어떻게 바뀌는지 살펴봅니다.

브라우저로 전환하거나 게임 창을 최소화해도 도시는 움직입니다. 일시정지, 대화, 연락처, 일지, 무기 선택 창을 열면 게임 시간이 멈추고 모니터 연결은 유지됩니다. [모니터 설정과 JSON 규격](monitoring/README.md)

## 빌드 및 실행

Windows에서 Visual Studio 2022의 **C++를 사용한 데스크톱 개발** 워크로드(v143, Windows SDK)를 설치하세요. 실행에는 OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.

**리소스 압축 풀기.** 게임 리소스는 `Resource/Runtime/game-assets.zip`에 들어 있습니다. 일반 빌드에서는 MSBuild가 자동으로 압축을 풉니다. 직접 풀려면 **저장소 루트**(`SimpleGame.sln`이 있는 폴더)에서 아래 명령을 실행하세요. 압축을 풀면 ZIP과 같은 폴더에 **`Resource/Runtime/game-assets.sgr`**가 생깁니다.

```powershell
Expand-Archive -LiteralPath .\Resource\Runtime\game-assets.zip -DestinationPath .\Resource\Runtime -Force
```

**컴파일 및 실행.** Visual Studio 2022용 Developer PowerShell을 열고 저장소 루트에서 실행하세요. Release 빌드는 빌드 명령과 실행 경로의 `Debug`를 `Release`로 바꾸면 됩니다.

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

Sinhang is an open-world RPG set in a port city with five connected districts. Even when you stand still, residents go to work, couriers carry news, and rival patrols clash. When fighting escalates into a district war, nearby residents seek shelter and couriers look for alternate routes.

A new game starts with 220 residents and 129 faction NPCs, 349 people in all. Explore Old Town, negotiate truces with patrols, or broker alliances between factions. Press **J** to check your standing, notoriety, and local tension.

## Watch the city with F1

The monitor requires Python 3.10 or later and a web browser. Start the game and press **F1** to open the [local dashboard](http://127.0.0.1:8765/). The game sends a JSON snapshot about once a second.

1. Check district cards for tension and travel restrictions.
2. Filter for alerted characters and select a combatant to see their position and their opponent’s ID.
3. Press **E** near a phone relay or checkpoint in the game. Check the district card for changes to phone connectivity and courier access.

The simulation continues while you use the browser or minimize the game. Pausing or opening dialogue, contacts, the journal, or the weapon wheel stops game time while the monitor stays connected. [Monitor settings and JSON schema in Korean](monitoring/README.md)

## Build and run

On Windows, install Visual Studio 2022 with **Desktop development with C++**, the v143 toolset, and the Windows SDK. The game requires an OpenGL 3.3 graphics driver.

**Extract the game assets.** MSBuild automatically unpacks `Resource/Runtime/game-assets.zip` during a normal build. To extract it manually, run this command from the **repository root** (the folder containing `SimpleGame.sln`). It places **`Resource/Runtime/game-assets.sgr`** beside the ZIP.

```powershell
Expand-Archive -LiteralPath .\Resource\Runtime\game-assets.zip -DestinationPath .\Resource\Runtime -Force
```

**Compile and launch.** Open Developer PowerShell for Visual Studio 2022 at the repository root. For a Release build, replace `Debug` with `Release` in the build command and executable path.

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
