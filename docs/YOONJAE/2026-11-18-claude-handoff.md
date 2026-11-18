# Claude 인수인계 프롬프트 — 경찰·아이템·곰덫

아래 현황을 읽고 현재 소스와 필요한 관련 부분만 대조해서 이어서 작업해줘. 이미 끝난 작업을 처음부터 다시 만들지 말고, 기존 공부용 한국어 주석을 보존하며 UTF-8로 저장해줘.

## 프로젝트와 권한
- 프로젝트: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project
- 브랜치 확인값: feat/itemsweaponsai. 작업 전 실제 브랜치를 다시 확인할 것.
- 엔진/빌드: C:\Program Files\Epic Games\UE_5.6, YoinkEditor Win64 Development.
- PIE·게임플레이 테스트는 사용자가 직접 함. 자동 PIE, 맵 저장·수정, 커밋·푸시는 하지 말 것. L_Match는 특히 건드리지 말 것.
- 현재 dirty한 Content, JYPTESTMAP, L_Lobby, L_Match, L_Title, 플레이어·곰덫 코드는 별도 작업이 섞여 있음. 통째 restore/reset/clean하거나 담당 범위를 넓히지 말 것.
- 사용자가 이 대화에서 경찰 관련 C++ 직접 구현을 허용했으며 구현·빌드까지 진행된 상태임. 아래 작업을 Claude가 이어받을 때 현재 소스를 기준으로 삼을 것.

## 반드시 유지할 최신 결정: 경찰 NavMesh 복귀는 제거
- 사용자는 복귀 기능 추가 뒤 추적 중 멈춤·계단 끼임을 보고했고, 복귀 코드를 원상 복구하고 NavMesh 위 스폰을 강화하라고 요청함.
- 런타임 복귀 기능을 다시 추가하거나 검색 반경·Tick 허용 오차를 늘려 해결하려 하지 말 것.
- Source\Yoink\Private\AI\Police\YKAIPoliceController_Navigation.cpp는 삭제함.
- Controller cpp/h의 복귀 선처리·상태·함수·경로 필터 변경·초기화 제거. 두 파일은 복귀 추가 전 5b74b3c와 공백을 제외한 내용이 일치하는 것을 확인함.
- Character cpp의 복귀 중 공격 제한과 돌진 Nav segment 검사를 제거함. 기존 추적·공격 처리를 유지함.
- 소켓 부착 손전등 등 StaticMesh 소품의 NoCollision/CanEverAffectNavigation=false 처리는 유지해야 함. 다른 경찰의 손전등에 실제로 끼던 문제와 관련된 별도 수정임.
- 관련 파일:
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\AI\Police\YKAIPoliceController.cpp
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Public\AI\Police\YKAIPoliceController.h
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\AI\Police\YKAIPoliceCharacter.cpp

## 경찰 스포너: 구현·컴파일 완료, PIE 미확인
- 파일: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\AI\Police\YKAIPoliceSpawner.cpp
- Nav 준비 확인, 같은 Recast NavData와 유효 필터로 스포너 위치 투영·도달 가능한 위치 추출, Null/Obstacle 제외, 실제 캡슐의 빈 공간·걸을 수 있는 바닥 검사, DontSpawnIfColliding으로 생성, 생성 후 실제 발 위치/공간 재검사를 추가함.
- 기본 필터와 implementation의 유효성을 검사한 후 복사함. 이전 빈 필터 역참조 크래시가 있었으므로 이 검사를 제거하지 말 것.
- CDO 캡슐은 저장된 상대 배율로 계산함. UE5.6 계산과 동일하게 반경=min(X,Y), 반높이=Z 배율 적용. 런타임은 scaled getter 사용.
- 기존 10회 시도·100000cm 반경·인원·최소 플레이어 거리·1초 재시도는 유지함.
- 측정값: 경찰 BP 캡슐 반경51cm/전체높이264cm, 현재 화면의 NavAgent 반경35cm/높이144cm. 스폰 공간 안전검사로 이후 모든 좁은 길·계단 통과까지 해결된 것은 아님. 사용자 승인 없이 Nav 설정·경찰 크기·맵을 바꾸지 말 것.

## 밀치기 실패로 보였던 테스트의 확인된 원인
- 화면에서 선택한 SM_ShoppingCart는 JYPTESTMAP의 StaticMeshActor_30임. 아이템 BP가 아님.
- Static·BlockAll·WorldStatic·CanEverAffectNavigation=true·물리 시뮬레이션 꺼짐. NavMesh를 깎으며 AYKBaseItem 캐스팅도 실패하므로 밀치기 대상이 아님.
- 실제 테스트 대상: /Game/AYoink/Items/Blueprints/Mart/BP_YKItem_ShoppingCart.
- 에디터 조사 시 아이템 BP 카트는 맵에 없었음. 이후 사용자가 배치를 바꿨을 수 있으므로 현재 상태는 재확인할 것. 카트를 임의 교체하거나 맵을 저장하지 않았음.
- 기존 밀치기: 좌우 실제 충돌 공간을 비교하고 넓은 방향 선택 → 해당 팔 몽타주 → 중간 시점에 수평 속도변화450cm/s를 한 번 적용. AddImpulse의 bVelChange=true로 질량과 무관하게 비슷하게 쳐냄.
- 유지할 코드: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\AI\Police\YKAIPoliceCharacter_Obstacle.cpp 및 Public\AI\Police\YKAIPoliceCharacter.h.
- 좌우 애니메이션/몽타주: /Game/AYoink/AI/Police/Animations/ItemPush/ 아래 Anim_YKPolice_ItemPush_Left/Right, AM_YKPolice_ItemPush_Left/Right. 각 팔 하위 뼈만 움직이도록 만들고 경찰 BP에 연결한 상태임.
- 실제 아이템 BP 밀치기의 최종 동작은 아직 사용자 확인을 받지 못함. 계단에서는 바닥 높이 허용조건·먼저 맞는 계단 충돌·시야 검사가 별도 제한이 될 수 있음. 올바른 BP로 재현한 결과를 먼저 받아 좁혀볼 것.
- BaseItem의 기존 컴포넌트 Nav 영향 false 처리는 유지. 일반 StaticMeshActor에는 적용되지 않음.

## 재줍기와 무기 점수
- 재줍기: 사용자가 가능하다고 직접 확인함. 공통 YKItemPhysics에서 착지 정리를 World/Dropped뿐 아니라 Deposited에서도 이어가도록 해 반납 후 다시 못 줍던 상태 경로를 수정함.
- 물리 공통화: StartSimulation/CheckForRest/StopAfterLanding/ApplyImpulse, weak 세션·예약 번호·월드 종료 정리. 최초 바닥 접촉 후1.5초, 0.25초 간격으로 착지/지지면 확인. Carry와 경찰이 재사용함.
- 관련 절대 경로:
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\Item\YKItemPhysics.cpp
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Public\Item\YKItemPhysics.h
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\Components\YKCarryComponent.cpp
- 무기 점수: ScoredItems를 weak item→실제 입금액 TMap으로 바꿔 출금 시 입금 때 더한 동일 금액을 차감함. 내구도 변화 후 반복 입출금으로 팀 점수가 남는 문제 대상이며 개인 누적 StolenValue는 바꾸지 않음.
- 관련 절대 경로: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\Item\Steal\YKStealDepositPoint.cpp 및 Public\Item\Steal\YKStealDepositPoint.h.
- 사용자는 아직 점수가 없어 무기 점수 검증을 후속 작업으로 넘김. 이 항목을 검증 완료로 쓰거나 지금 자동 테스트하지 말 것.

## 곰덫: Claude 쪽 구현과 새 외형 시안
- 공용 일지 20261118-002가 Claude 쪽 진행 내역임. 최신 실제 소스를 기준으로 이어갈 것. 이 항목은 다른 작성자 기록이므로 임의로 고치지 말 것.
- 마지막 기록된 사용자 규칙: 미믹처럼 Z 키로 자기 팀 아지트에 바로 설치, 1인당 활성 덫1개, 누군가 밟아 사라져야 다시 설치 가능. 상대 팀 플레이어만 Stunned, 설치한 팀만 외형이 보임. 경찰과 같은 팀은 무시. 상대 팀에서 숨겨져도 서버 겹침은 유지.
- 구현 경로: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\Source\Yoink\Private\Item\UseAble\YKBearTrap.cpp 및 Public\Item\UseAble\YKBearTrap.h, 플레이어 캐릭터/컨트롤러의 Z 입력·서버 요청 연결.
- 기록상 /Game/AYoink/Items/Trap/BP_YKBearTrap, BP_YKBearTrapItem이 있고 임시 메시가 납작한 엔진 원기둥임. 예전 들고 쓰는 아이템 설명과 최신 Z 직접 설치 규칙을 혼동하지 말 것.
- Stunned 지속시간1.5초와 기획서의3초, 실제 BP/DT 연결 상태는 해당 작업의 미확인/후속 항목임. 이 전달문에서 새 값으로 확정하지 않음.
- 새 요청은 게임 분위기에 어울리는 곰덫4면 시안과 프롬프트임. 시안 생성·파일 저장만 완료했고, 3D 메시 제작·임포트·곰덫 적용은 하지 않음. 외형 최종 승인도 아직 받지 않음.
- 외형 제안: 둥글고 두툼한 로우폴리 회청색 금속, 넓고 둔한 은색 이빨, 노란 발바닥 발판, 단순 경첩과 스프링. 동일한 열린 덫의 FRONT/BACK/LEFT/RIGHT 2×2 시트.
- 최신 요청은 정면·후면·좌측·우측을 각각 저장한 4개 개별 PNG임. 기존 2×2 시트도 보존함.
- 파일:
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\bear-trap-fourview-v1.png
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\bear-trap-front-v1.png
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\bear-trap-back-v1.png
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\bear-trap-left-v1.png
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\bear-trap-right-v1.png
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\generation-prompt-v1.txt (실제 이미지 생성 프롬프트)
  - C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\assets\bear-trap\meshy-prompt-v1.txt (3D 생성용)
- 아직 FBX가 없으므로 메시 적용까지 끝났다고 하지 말 것. 사용자가 메시를 가져오거나 추가 제작을 맡기면 그 범위를 이어갈 것.

## 이전에 확정한 아이템·스폰 기획 참고
- 아래는 대화에서 사용자가 정한 기획임. 이번 전달 정리에서 과거 모든 에셋의 적용 완료 여부를 다시 검수한 것은 아니므로 신규 할 일로 자동 확대하지 말 것.
- 모든 일반 아이템은 첫날에 최소~최대 수량을 무작위로 생성하고 자원을 쟁탈함. 3일 차에만 다이아몬드1개를 은행 금고 안에 새로 생성함. L_Match의 임시20초 진행 데이터는 바꾸지 말 것.
- 전체 공통은 의자. 은행가 공통은 큰 돈·골드바·동상, 식당가 공통은 작은 돈·우유·쿠키임. 식당가는 카페·식당·마트 모두를 뜻함. 동상은 팀원이 올리기로 말한 상태였음.
- 작은 돈 메시: /Game/AYoink/Items/Asset/MonnyBox/Bundle_11_Print.Bundle_11_Print. 기존 돈다발은 큰 돈으로 구분. 골드바는 사용자가 SM_Goldbar_B_170 선택.
- 보석점은 MS_Emerald·MS_Sapphire, 마지막 날 다이아몬드는 MS_Diamond. 음식 닭다리·피자·우유·커피·쿠키는 SnackItem의 스태미나 회복을 사용하며 마트 카트는 스낵이 아님. 메시 선택·정확한 수치는 사용자가 정함.
- 아이템 BP는 부모 클래스에 맞게 만들고 DT_ItemTable·RowName을 연결하는 기존 구조를 유지함. 공통/은행가/식당가 폴더 구분 요청도 있었음. 완료 여부가 필요하면 관련 에셋만 확인할 것.
- 가짜 금괴/미믹은 처음부터 나쁜 골드바 외형, 금괴 그대로 공전·통통 뛰기, 자기 팀 쪽에 설치하는 방향으로 확정했음. 이 작업을 경찰/곰덫 후속 작업과 섞어 임의 변경하지 말 것.

## 확인 결과와 다음 단계
- 2026-11-18 마지막 일반 빌드: YoinkEditor Win64 Development, 종료코드0, Result: Succeeded, 39.07초. 컴파일·DLL 링크 완료, 엔진 기존 C4996 경고만 있었음.
- 빌드 로그: C:\Users\yoonj\.codex\visualizations\2026\11\17\01a1e723-a33a-7b93-9492-655a5c7a21fd\police-markerless-mocap\build-police-nav-spawn-rollback.log.
- 그 빌드는 당시 체크아웃의 곰덫/플레이어 소스도 포함함. 이후 다른 작업으로 소스가 바뀌었다면 이 성공을 새 변경의 빌드 성공으로 간주하지 말 것.
- 관련 소스 UTF-8·대체문자 없음, git diff --check 및 복귀 코드 이름 잔존 없음 확인. PIE는 실행하지 않음.
- 우선 이어받을 일: 현황을 짧게 확인하고 사용자의 새 테스트 결과/곰덫 메시 입력에 맞춰 필요한 범위만 진행. 경찰 테스트는 정상 아이템 BP와 NavMesh 스폰부터 확인. 무기 점수 검증은 보류 유지.
- 공용 일지: C:\Users\yoonj\.claude\til-log\data\2026\11\18.md, 경찰 최신 내역은 20261118-001 마지막의 결정8/빌드 결과, 곰덫은002, 시안/전달은003.
- 팀 일지: C:\Unreal_Engine_Projects\10th-Team5-CH4-Project\docs\YOONJAE\2026-11-18.md.
- 회신은 변경 파일:줄 링크, 실제 빌드/실행 여부, 남은 확인 사항으로 짧게 정리할 것. 의도·감정·선택 이유를 지어내지 말 것.
