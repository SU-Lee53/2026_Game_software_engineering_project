# 그래픽 리소스

초기 Blender 리소스 팩은 `IndustrialLowPoly/`에 있습니다.

- [구성·조립·검증 안내](IndustrialLowPoly/README_KO.md)
- [애니메이션 조합 안내](IndustrialLowPoly/Documentation/ANIMATION_GUIDE_KO.md)
- [기계 판독용 전환 명세](IndustrialLowPoly/Documentation/AnimationGraph.json)

편집할 `.blend`는 `IndustrialLowPoly/Source/`, 내보낸 `.glb`는 `IndustrialLowPoly/Exports/`에 있습니다.
도시 추가 주문 납품: 모델 69종 / LOD 포함 GLB 138개. 이 중 도로·근무 추가 주문은 29종입니다.

- [도시 모델 전체 미리보기](IndustrialLowPoly/Previews/City/00_Overview.png)
- [경계석 추가 12종](IndustrialLowPoly/Previews/City/03_Curbs.png)
- [근무·가로 소품 추가 17종](IndustrialLowPoly/Previews/City/04_DutyProps.png)
- [도시 리소스 카탈로그](IndustrialLowPoly/Documentation/CityAssetCatalog.json)

City 모델 69종과 LOD 138개를 런타임에 연결했습니다. 기존 Y-up 모델과 구별해 Z-up 원본을 그대로 가져옵니다.
건물 332동을 교체하고, 랜드마크·가로 시설·정비/보급 소품·경계석·수변 모듈을 배치했습니다.

- [적용 내역 및 수동 확인 항목](CITY_MODEL_INTEGRATION.md)
- [생성된 모델별 배치 보고서](City/model-integration.json)

원본 Blender/GLB와 제작 카탈로그는 보존합니다. 제작 카탈로그의 pending 표시는 납품 당시 상태이며,
현재 게임 연결 상태는 위 적용 내역과 런타임/도시 생성 결과를 기준으로 합니다.