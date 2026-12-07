# 36단계 폴리지와 애니메이션 제작 도구 경고 점검

GameMap을 오프스크린 PIE에서 열고 읽기 전용으로 검사했다. UE의 폴리지 로더에서 해당 경고는 같은 기반 컴포넌트 참조를 역방향 캐시에 추가할 때 발생한다. 로그에 나온 두 지형 컴포넌트 LandscapeHeightfieldCollisionComponent_387과 _403의 경계 중심에서 수직 충돌 조회가 모두 성공했다.

폴리지 컴포넌트 23개의 인스턴스 40,620개를 집계했다. 컴포넌트별 첫·중간·마지막 표본 총 69개에서 유효한 월드 위치를 읽었다. 표본의 수직 단순 충돌 조회는 58개에서 메시를 맞혔다. 나머지 11개는 피벗을 지나는 수직 조회가 메시를 통과한 사례로 기록했으며, 이 표본만으로 모든 개체의 충돌을 판정할 수 없다. 오프스크린 캡처에서 시작 지점의 숲과 지형이 렌더링된 것을 확인했다. 별도 NavMesh 검사에서 몬스터가 대상을 획득한 뒤 5,535유닛에서 245유닛까지 접근했다.

FootstepEffectTagModifier에는 등록되지 않은 AnimEffect.Footstep.Land 태그와 AddEffectNotifyAndSetParams의 미해석 SetParameters 호출이 있다. 제작 도구가 기존 33단계 IoStore 목록에 없고 네이티브 발소리 경로가 별도 사운드 큐를 사용함을 확인했다. 이 단계에서 맵과 애니메이션 에셋을 저장하거나 Modifier를 실행하지 않았다.

계측은 Saved/phase36_foliage.json에 있으며 화면 캡처는 Saved/Phase36_GameMap.png에 있다.

```powershell
& Tools/Migration/Phase36/VerifyFoliage.ps1
& Tools/Migration/Phase27/VerifyPhase27Runtime.ps1 -NavigationOnly -NavigationPhase 36
```
