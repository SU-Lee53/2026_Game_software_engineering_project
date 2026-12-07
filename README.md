# 신항 / 살아 있는 도시

[English](#english)

항구도시 신항에서 사라진 증거 가방을 추적하는 액션 어드벤처입니다. 주민에게 단서를 묻고 경비대보다 먼저 가방을 찾아보세요. 누구에게 증거를 넘기느냐에 따라 세력 관계와 이후 사건이 달라집니다.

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
| C / J / M | 연락처 / 사건 일지 / 미니맵 전환 |
| V | 스쿠터 타기·내리기. 운전 중 WASD로 조향·가속, Space로 제동 |
| Esc | 일시 정지. 정지 중 S로 저장, L로 불러오기, N으로 새 게임 |

---

<a id="english"></a>

# Sinhang / Living City

An action-adventure game about a missing evidence bag in the port city of Sinhang. Talk to residents and follow their leads to reach the bag before security does. Who gets the evidence changes faction relationships and how the story unfolds.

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
| C / J / M | Contacts / journal / cycle minimap views |
| V | Mount or dismount the scooter. While riding, use WASD to steer and accelerate, Space to brake |
| Esc | Pause. While paused, S saves, L loads, and N starts a new game |
