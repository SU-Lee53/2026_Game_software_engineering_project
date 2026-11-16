# Ash District — 로우폴리 조립형 그래픽 리소스

현대의 쇠락한 공업도시를 배경으로 한 리소스 팩 v0.4입니다. 차가운 회색·청회색·탁한 올리브에 녹슨 적갈색과 바랜 황갈색을 사용했습니다. 모든 메시·리깅·애니메이션·텍스처는 Blender 5.2.2 LTS에서 생성했습니다.

## 구성

- 인간: 7등신 공통 골격, 교체 파츠 52개, 민간인·노동자·경비원·생존자 조합 4종.
- 개: 로트와일러·저먼 셰퍼드, 공통 골격, 교체 파츠 40개, 일반·작업용 조합 4종. 과장된 눈·턱·다리 형태를 자연스럽게 재제작했습니다.
- 건축·집기: 2m 단위 벽·바닥·지붕·울타리·계단, 주택 조합 3종, 가구·식기·생활도구. 총 47개 내보내기 파일.
- 자연: 나무 3종, 식생 4종, 바위 3종, 잔해·통나무·지면 4종·경사 지면·물 2종. 총 19개.
- 확장 NPC: 새 교체 파츠 82개, 지구별 주민·직업·전달자 및 세력별 주둔·야외 조합 20종. 원래 인간 골격과 호환됩니다.
- 5개 지구 건물: 용도별 프리팹 43종, 벽 모듈 25종, 전화 중계함·검문 차단기 2종.
- 도시 확장: 건물·랜드마크·수변·도로·근무 소품 69종, LOD 포함 GLB 138개. 이 중 추가 도로·근무 주문은 29종입니다.
- 전체: GLB 476개, 편집용 Blender 원본 8개, 재질 텍스처 43개.
- 인간·개 각각 14개 클립. 문·창·대문·수납장·사물함 개폐와 식생·물 반복 동작까지 고유 애니메이션 이름 50개. 확장 NPC에는 작업·대화·전화·경계·피신·운반 동작도 포함합니다.

## 먼저 열어볼 파일

| 목적 | 파일 |
| --- | --- |
| 지구별 건물·모듈 | `Source/Village_Expansion.blend` |
| 확장 NPC·일상 동작 | `Source/NPC_Districts.blend` |
| 지구·건물명·NPC 대응표 | `Documentation/VillageAssetMap.json` |
| 새 외관 미리보기 | `Previews/Revision02/` |
| 인간 파츠와 동작 | `Source/Humans_Modular.blend` |
| 개 파츠와 동작 | `Source/Dogs_Modular.blend` |
| 건축 모듈·주택·집기 | `Source/Architecture_And_Props.blend` |
| 자연·바람·물 | `Source/Nature_And_Water.blend` |
| 바로 불러올 인간·개 | `Exports/Humans/Presets/`, `Exports/Dogs/Presets/` |
| 부위별 파일 | `Exports/Humans/Parts/`, `Exports/Dogs/Parts/` |
| 모든 리소스 목록·삼각형 수 | `Documentation/AssetCatalog.json` |
| 애니메이션 조합 명세 | `Documentation/AnimationGraph.json` |
| 수치·파일 검증 결과 | `Documentation/ValidationReport.json` |

## 파츠 사용

Blender 원본은 기본 조합 한 벌만 보이며, 대체 파츠는 원래 위치에서 숨겨져 있습니다. Outliner의 `Parts__` 컬렉션에서 같은 슬롯의 기존 메시를 숨기고 대체 메시를 표시하세요. 원점이나 뼈를 옮길 필요가 없습니다. 동작은 골격을 선택한 뒤 Action Editor에서 `H_` 또는 `D_`로 시작하는 액션을 선택합니다.

외부 프로그램에서 GLB 파츠를 따로 불러오면 골격이 중복될 수 있습니다. 같은 `skeleton_id`의 뼈 이름을 기준으로 기존 골격에 다시 연결하고 원래 inverse bind matrix를 유지해야 합니다. 이 팩의 파츠 사이 골격 이름과 바인드 포즈 일치는 파일 수치로 검사했습니다.

인간 기본 신체의 키는 1.75m, 머리 높이는 0.25m입니다. 머리장식은 이 높이에 포함하지 않습니다. 골격은 `AD_HUMAN_V1`, 개는 `AD_DOG_V1`입니다. 한 신체 슬롯에는 메시 하나를 사용합니다. 얼굴·목·가방 등 별도 슬롯은 추가할 수 있습니다. 옷을 포함한 상의·팔다리 파츠는 해당 신체 슬롯을 대체합니다.

개는 같은 골격을 사용하되 머리·주둥이·아래턱·귀는 같은 품종으로 묶는 것을 권장합니다. 로트와일러는 넓은 머리와 체형·접힌 귀·검정과 황갈색 무늬, 셰퍼드는 긴 주둥이·직립 귀·등의 검은 무늬로 구분했습니다. 목줄 연결용 `socket_leash`가 있습니다.

## 좌표·크기·재질

기존 인간·개·환경 팩은 Blender: 미터, Z 위쪽, -Y 정면. GLB: 미터, Y 위쪽, +Z 정면. 새 `Exports/City` 모델은 주문 규격에 따라 GLB도 Z 위쪽·-Y 정면·단위 1=월드 1을 사용합니다. 내보내기에서 축 변환을 이미 적용했으므로 중복 변환하지 마세요. 파츠의 공통 원점을 유지하고 개별 메시를 중앙 정렬하지 마세요.

건축물은 2m 간격, 층고 2.8m입니다. 벽의 원점은 바닥 중앙이며 양 끝은 X=-1m/+1m입니다. 바닥 윗면은 Z=0, 지붕은 Z=2.8에 배치합니다. `Documentation/EnvironmentAssembly.json`에 문·창 개구부와 계단 치수가 있습니다. 주택 GLB는 모듈을 합치지 않고 개별 노드로 보존했습니다. 예시 주택의 닫힌 문·창은 정적 메시이므로 움직이려면 별도 골격형 문·창 모듈로 교체합니다.

14개 표면에 각각 256×256 PNG BaseColor·Roughness·Normal을 제공합니다. 콘크리트, 회벽, 녹슨 금속, 강철, 목재, 천, 아스팔트, 흙, 풀, 나무껍질, 잎, 물, 벽돌, 진흙입니다. 반복 가능한 텍스처이며 노멀 맵은 OpenGL +Y 방식입니다. 재질과 이미지는 `.blend`와 GLB 안에도 포함되어 있습니다. 단색 피부·털·고무·가죽 등은 PBR 재질 값으로 제공합니다.

## 애니메이션과 검증 범위

걷기·뛰기·회전·공격·점프는 인간과 개에 적용했습니다. 고정 건축물·집기는 정적 메시이며, 움직이는 문·창·대문·수납장·사물함에는 전용 골격이 있습니다. 나무·식생·물에도 반복 동작용 골격을 적용했습니다.

애니메이션은 30fps이며 모든 GLB 클립은 0초부터 시작합니다. 자세한 전환 방식과 점프의 수직 이동 처리 방법은 `Documentation/ANIMATION_GUIDE_KO.md`를 읽어주세요. `AnimationGraph.json`의 속도와 블렌드 시간은 게임 구현을 위한 시작값이며 플레이 테스트로 조정해야 합니다.

검증은 파일 구조, UV, 삼각형, 가중치, 골격 호환, 루프의 시작/끝, 점프 구간 연결, 텍스처 포함 및 대표 파일 재가져오기를 대상으로 수행했습니다. 게임 빌드·실행이나 화면 평가는 수행하지 않았습니다. v0.2는 대표 모델의 Blender 미리보기로 외관과 자세를 확인했습니다. 실제 게임의 발 접지·충돌·블렌딩·소품 접촉은 실행 환경에서 조정해야 합니다. 충돌체·게임 로직·애니메이션 컨트롤러는 포함하지 않습니다.

## 폴더

`Source/`: 편집 원본. `Exports/`: GLB. `Textures/`: 원본 재질 이미지. `Previews/`: 자동 렌더 미리보기. `Documentation/`: 조립·전환·검증 명세. `_Authoring/`: 이 리소스를 만든 Blender 제작용 스크립트. `Logs/`: 생성·검증 기록.

이 작업에서 파일을 생성·수정한 범위는 `Resource` 폴더 안입니다. 게임 프로젝트 코드는 수정하지 않았습니다. 외부 모델·텍스처는 가져오지 않았습니다.
## v0.2 마을·NPC 대응

신항은 청회색 생활복·주거시설, 제철은 적갈색 작업복·벽돌 공장, 시장은 황갈색 상인·차양 점포, 항만은 청록 작업복·콘크리트 창고, 구릉은 올리브 생활복·목재 박공지붕을 사용합니다. 세력은 Security·Organization·Smugglers·Rangers·Union의 색과 흉장으로 구분합니다.

`Documentation/VillageAssetMap.json`에는 현재 게임 건물의 영문 이름과 GLB 경로, 주민 100명·주둔 20명·야외 세력 100명의 조합 예시가 있습니다. 이는 파츠 조합과 배치 참고 데이터이며 개별 NPC를 게임에 생성하는 코드는 포함하지 않습니다. 게임 좌표 단위와 모델의 미터 단위를 맞춘 뒤 배치하세요. 건물은 외관 프리팹이며 전체 마을 장면·방 내부·충돌체는 포함하지 않습니다.

`Documentation/NPCDistrictAssembly.json`은 파츠·슬롯·완성 조합, `NPCRoutineAnimation.json`은 일상 동작 전환 정보입니다. 전화 시 `H_Accessory_Handset`을 표시합니다. 기존 `AnimationGraph.json`의 이동·회전·점프 전환 규칙을 함께 사용하세요.

`Previews/Revision02`에 새 외관 PNG와 개 걷기 GIF를 저장했습니다. `PreviewDocument`의 기존 HTML·Word 문서는 v0.1 기록이므로 새 개와 추가 모델은 이 폴더의 최신 미리보기를 참고하세요. 이전 개 원본은 `Archive/Dogs_v01`에 보관했습니다.

## v0.3 텍스처 줄무늬 제거

기존 텍스처의 규칙적인 사선 파형과 촘촘한 결을 제거했습니다. 지면·콘크리트·회벽·천은 평탄한 색으로 정리하고, 목재·금속 등은 낮은 대비의 불규칙 얼룩만 남겼습니다. 노멀은 평탄하게, 거칠기는 균일하게 바꾸었습니다. 단색 피부·털·세력 색은 유지했습니다.

PNG 42장과 편집 원본 6개의 패킹 이미지, GLB 내장 이미지, `Resource/Runtime/game-assets.sgr`의 실제 게임 텍스처 14개 층을 함께 갱신했습니다. 메시·UV·골격·애니메이션 데이터와 런타임 모델 배치는 그대로 유지했습니다. 제작 스크립트도 수정해 다시 생성할 때 사선 무늬가 생기지 않게 했습니다. 게임을 완전히 종료하고 다시 실행하면 새 런타임 텍스처를 읽습니다. 게임 빌드·실행은 수행하지 않았습니다.

`Previews/TextureRevision03/Before_After.png`에서 반복 패턴을 비교할 수 있습니다. 검증 기록은 `Documentation/TextureRevision03.json`, 이전 텍스처와 Blender 원본은 `Archive/Textures_v02_Original`에 있습니다. 이전 미리보기 문서는 당시 재질을 보여주는 기록입니다.

## v0.4 도시·도로·근무 소품

`CITY_ASSET_REQUESTS.md`와 `CITY_STREETS_AND_DUTIES.md`의 주문을 반영했습니다. 최초 도시 주문 40종에 추가 주문 29종을 더해, 총 69종과 LOD0/LOD1 GLB 138개를 납품했습니다. 최초 80개 GLB는 해시가 동일하게 유지됩니다.

추가 모델은 경계석 12종과 근무·가로 소품 17종입니다. 곡선·사선·45/90도 코너·T자 분기·차량 진입 턱을 짧은 모듈로 만들었습니다. 정비 작업대 2종, 공구 서랍장, 열린/닫힌 공구 상자, 공구 세트, 계량기, 배전반, 카트 2종, 팔레트 잭, 팔레트·포대 적재물, 보행 안내판 2종, 자전거 거치대 2종을 추가했습니다. 버스 정류장과 구역 표지는 먼저 만든 각 3종을 재사용합니다. 쌍굴뚝 권장 위치는 (222,632)/(222,646)으로 갱신했습니다.

| 확인할 내용 | 파일 |
| --- | --- |
| 전체 대표 미리보기 | [00_Overview.png](Previews/City/00_Overview.png) |
| 건물 / 가로·수변 목록 | [건물 20종](Previews/City/01_Buildings.png) / [가로·수변 20종](Previews/City/02_StreetAndWaterfront.png) |
| 추가 주문 미리보기 | [경계석 12종](Previews/City/03_Curbs.png) / [근무·가로 소품 17종](Previews/City/04_DutyProps.png) |
| 최초 도시 모델 편집 원본 | [City_AssetLibrary.blend](Source/City/City_AssetLibrary.blend) |
| 추가 도로·근무 모델 편집 원본 | [City_StreetAndDutyLibrary.blend](Source/City/City_StreetAndDutyLibrary.blend) |
| 크기·충돌·재료·LOD·문·피벗·출처 | [CityAssetCatalog.json](Documentation/CityAssetCatalog.json) |
| 경계석 연결점과 조립 예시 | [CityStreetModuleConnections.json](Documentation/CityStreetModuleConnections.json) |
| 배치 후보와 근무 지점 참고 | [CityPlacementCandidates.json](Documentation/CityPlacementCandidates.json) |
| 모델 수치 검증 / 통합 검사 | [CityAssetValidation.json](Documentation/CityAssetValidation.json) / [CityIntegrationChecks.json](Documentation/CityIntegrationChecks.json) |

새 City 모델은 **Z-up, 정면 -Y, 바닥 Z=0, 스케일 1**입니다. 기존 GLB용 축 변환을 중복 적용하지 마세요. 경계석은 연결점의 위치·바깥쪽 접선·윗면 높이를 맞춥니다. R4/22.5도는 4개, R8/15도는 6개로 90도를 만듭니다. 차량 진입 구간은 1m 낮춤 전이 + 2m 낮은 턱 + 1m 높임 전이입니다. T자 분기는 양쪽 귀환 모듈을 배치하고 차로 입구를 비워 둡니다. 연결점 14쌍의 위치·방향·높이를 수치 검사했습니다. `Assembly_*.png`에는 실제 모듈로 조립한 예시가 있습니다.

움직이지 않는 City 소품에는 골격이나 애니메이션을 추가하지 않았습니다. 작업대 높이, 공구 놓는 위치, 카트 손잡이, 선택적으로 움직일 수 있는 덮개·바퀴의 노드와 피벗을 기록했습니다. NPC는 기존 `H_WorkIdle`·`H_CarryWalk`를 참고하되 손목과 소품의 접촉 자세는 게임 통합 시 맞춰야 합니다. 경계석을 통행 불가인 높은 직사각형 장애물로 취급하지 말고, 기존 3단위 보행 여유와 NPC 근무·퀘스트 접근 공간을 유지하세요. 좌표가 없는 항목은 안전한 최종 배치가 아직 정해지지 않은 모듈이며, 기록된 NPC 작업 좌표는 소품의 설치 원점이 아닙니다.

전체 GLB 476개와 Blender 원본 8개, 도시 GLB 138개의 구조·UV·치수·삼각형 예산 검사를 통과했습니다. 기존 도시 배치 검사 14개도 통과했습니다. 리소스 팩 검사 13개 중 2개는 런타임 manifest에 새 58개 GLB 목록과 갱신된 카탈로그 해시가 아직 반영되지 않아 실패했습니다. 다음 게임 통합에서 City 수집·Z-up 바인딩을 추가하고 `prepare_resources.py` → `prepare_city.py` 순서로 생성 데이터를 갱신해야 합니다. 이 납품에서는 런타임 팩·도시 배치·게임 코드를 변경하거나 게임을 빌드·실행하지 않았습니다.