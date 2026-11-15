# Wandering 랜드스케이프 제작 기준

[Wandering_Landscape_Concept_v001.png](Wandering_Landscape_Concept_v001.png)를 최종 룩의 기준으로 삼는다. `World_Layout_v003.png`는 강, 도하, 이동로, 지역 배치의 기준이다. 기존 HeightMap과 WeightMap을 전제로 두지 않고 지형을 새로 잡는다.

1. 평지의 높낮이와 표면
2. 나무의 크기, 색, 군락 밀도
3. 산의 실루엣과 암반, 북부 설선
4. 강과 해안의 물, 얕은 물과 물가

각 단계에서 실사 시안에 가까운 무료 Fab 에셋을 선정하고 UE 적용 방법을 안내한다. 적용 후 받은 스크린샷을 같은 구도의 시안과 비교하고, 유사도와 차이, 우선 수정할 항목을 정리한 뒤 다음 단계로 넘어간다.

## 현재 단계 · 평지

중원은 완만하고 넓은 올리브색 초지로 잡는다. 서역의 황토색은 중원으로 들어오면서 넓고 불규칙하게 섞이게 한다. 흙길은 주변 초지보다 밝게 두되 멀리서 은은하게 이어지게 한다.

- `Grass` · [Wild Grass](https://www.fab.com/listings/459a98c9-6424-4a96-a625-1d915f153c8b)
- `DryGround` · [Rocky Sand](https://www.fab.com/listings/a913d25a-5488-4293-9049-8c942a4f8332)
- `Road` · [Dirt Ground](https://www.fab.com/listings/55e27fb6-a4d2-4438-9cb4-1452ebe4d369)

첫 검토는 북쪽이 위에 오고 맵 전체가 보이는 Lit 탑뷰를 기준으로 한다. 중원과 서역 경계의 근접 컷이 있으면 텍스처 반복과 페인트 경계도 확인한다.
