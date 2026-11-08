# 2026-11-06 작업일지

## [20261106-이희중-01] 경기 단계 관리 및 서버 타이머 구현

- 작업일: 2026-11-06
- 작성자: 이희중
- 프로젝트: Yoink
- 변경 위치:
  - `Source/Yoink/Public/Core/Steal/YKStealGameMode.h`
  - `Source/Yoink/Private/Core/Steal/YKStealGameMode.cpp`
  - `Source/Yoink/Public/Core/Steal/YKStealGameState.h`
  - `Source/Yoink/Private/Core/Steal/YKStealGameState.cpp`
  - `Source/Yoink/Public/Core/Steal/YKStealPhaseData.h`
  - `Source/Yoink/Private/Core/Steal/YKStealPhaseData.cpp`
  - `Source/Yoink/Public/Core/YKTypes.h`
- 작업 단계: 설계 / 직접 구현 / 코드 검토
- 태그: `UnrealEngine`, `C++`, `GameMode`, `GameState`, `DataAsset`, `Timer`, `Replication`
- 요약:
  - 경기 단계 정보를 DataAsset으로 관리하도록 구성했다.
  - GameMode에서 경기 시작, 단계별 시간 관리 및 자동 단계 전환을 담당하도록 구현했다.
  - GameState에서 현재 경기 단계와 단계 종료 서버 시간을 복제하도록 구성했다.
  - 마지막 단계 종료 시 Finished 상태로 변경하도록 구현했다.
  - 클라이언트의 남은 시간 계산 및 UI 표시는 후속 작업으로 남겼다.
- 근거: 2026-11-06 작업 대화 및 업로드된 최신 C++ 소스 파일.

### 학습 및 적용

- 학습 내용:
  - `UPrimaryDataAsset`을 활용한 게임 설정 데이터 관리 방법.
  - `AGameMode`와 `AGameState`의 역할 및 차이.
  - `StartPlay()`를 이용한 GameMode의 플레이 시작 처리.
  - `FTimerHandle`과 `GetWorldTimerManager()`를 이용한 서버 타이머 관리.
  - `GetServerWorldTimeSeconds()`를 이용한 서버 시간 기준 동기화.
  - `UPROPERTY(Replicated)`와 `DOREPLIFETIME`을 이용한 변수 복제.

- 학습 과정:
  - 경기 단계와 단계별 시간을 GameMode에 직접 하드코딩하는 대신 DataAsset으로 분리하는 구조를 학습했다.
  - GameMode가 경기 진행을 통제하고 GameState가 클라이언트에 필요한 경기 정보를 복제하는 구조를 구성했다.
  - 서버에서 종료 시각을 계산하고 이를 GameState에 전달하는 방식으로 타이머 동기화 구조를 설계했다.

- 적용 내용:
  - `FStealPhaseInfo` 구조체를 통해 경기 단계와 진행 시간을 관리하도록 구성했다.
  - `UYKStealPhaseData`에 단계별 정보를 저장하는 `PhaseList`를 추가했다.
  - `AYKStealGameMode`에 `PhaseData`, `CurrentPhaseIndex`, `PhaseTimerHandle`을 추가했다.
  - `StartPlay()`에서 DataAsset을 검증하고 첫 번째 경기 단계를 시작하도록 구현했다.
  - `ValidatePhaseData()`에서 DataAsset 존재 여부, 단계 목록 및 진행 시간 등을 검사하도록 구현했다.
  - `StartPhase()`에서 현재 단계를 GameState에 전달하고 단계 종료 타이머를 실행하도록 구현했다.
  - `AdvancePhase()`에서 다음 단계로 자동 전환하고 모든 단계가 종료되면 Finished 상태로 변경하도록 구현했다.
  - `AYKStealGameState`에서 현재 단계, 단계 종료 서버 시간, 공개 점수 및 남은 고가치 아이템 개수를 관리하도록 구성했다.

### 의사결정

#### 1. 경기 단계 데이터 관리 방식

- 상황:
  - 경기 단계와 각 단계의 진행 시간을 관리할 데이터 구조가 필요했다.
- 고려한 방안:
  - GameMode 내부에 단계별 시간을 직접 작성하는 방식.
  - DataAsset을 통해 단계별 정보를 별도로 관리하는 방식.
- 선택:
  - `UYKStealPhaseData`를 사용해 단계별 정보를 별도로 관리.
- 이유:
  - DataAsset을 이용하면 에디터에서 단계별 진행 시간을 조정할 수 있고, 게임 로직과 설정 데이터를 분리할 수 있다.
- 결과:
  - `FStealPhaseInfo`와 `UYKStealPhaseData`를 구성했다.
  - DataAsset에 저장된 순서대로 경기 단계가 진행되도록 구현했다.

#### 2. 경기 진행 관리 주체

- 상황:
  - 멀티플레이 환경에서 모든 플레이어가 동일한 경기 단계와 진행 시간을 확인할 수 있어야 했다.
- 고려한 방안:
  - GameMode에서 경기 진행을 관리하고 GameState에 결과를 전달하는 방식.
- 선택:
  - GameMode가 경기 진행을 통제하고 GameState가 복제 가능한 경기 정보를 보관하는 방식.
- 이유:
  - GameMode는 서버에서 경기 규칙을 통제하고, GameState는 모든 플레이어에게 공유해야 하는 경기 정보를 전달하는 역할을 담당하기 때문이다.
- 결과:
  - `AYKStealGameMode`가 단계 전환을 담당하도록 구현했다.
  - `AYKStealGameState`에서 현재 단계와 종료 서버 시간을 복제하도록 구성했다.

#### 3. 타이머 동기화 방식

- 상황:
  - 멀티플레이에서 플레이어마다 별도의 카운트다운을 실행하면 시간이 어긋날 가능성이 있다.
- 고려한 방안:
  - 남은 시간을 매초 GameState에 갱신하여 복제하는 방식.
  - 종료 서버 시간을 복제하고 각 클라이언트가 남은 시간을 계산하는 방식.
- 선택:
  - 종료 서버 시간을 복제하고 서버 시간과 비교하는 방식.
- 이유:
  - 매초 남은 시간을 복제하지 않아도 클라이언트에서 남은 시간을 계산할 수 있기 때문이다.
- 결과:
  - GameMode에서 `GetServerWorldTimeSeconds()`를 기준으로 종료 서버 시간을 계산한다.
  - GameState의 `PhaseEndServerTime`에 종료 시각을 저장하고 복제하도록 구현했다.
  - 클라이언트의 남은 시간 계산 함수와 UI 표시는 후속 작업으로 남겼다.

### 트러블슈팅

- 증상:
  - 경기 단계 종료 후 마지막 단계와 경기 종료 상태를 구분할 필요가 있었다.
- 원인:
  - 기존 경기 단계 enum에 명확한 종료 상태가 정의되어 있지 않았다.
- 시도와 결과:
  - `EYKPhase`에 `Finished`를 추가했다.
  - 마지막 단계 이후 다음 단계가 없으면 GameState의 현재 단계를 Finished로 변경하도록 구현했다.
- 해결 상태: 코드 반영 완료. 실제 게임 실행 검증은 미확인.

### 이해한 점과 후속 작업

- 작성자가 이해한 점:
  - GameMode는 서버에서 경기 진행과 규칙을 통제한다.
  - GameState는 클라이언트가 확인해야 하는 경기 상태를 복제한다.
  - DataAsset은 게임 진행에 필요한 설정 데이터를 별도로 관리하는 데 사용할 수 있다.
  - 서버에서 종료 서버 시간을 전달하면 클라이언트마다 별도의 경기 타이머를 동기화할 필요가 없다.

- 다음에 할 일:
  1. GameState에 `GetRemainingPhaseTime()` 함수를 추가하여 남은 시간을 계산한다.
  2. 클라이언트에서 GameState의 종료 서버 시간을 기준으로 남은 시간을 확인한다.
  3. Widget Blueprint를 생성하고 현재 경기 단계와 남은 시간을 표시한다.
  4. 남은 시간을 `MM:SS` 형식으로 변환한다.
  5. 멀티플레이 환경에서 서버와 클라이언트의 단계 및 시간 동기화를 테스트한다.
  6. 이후 루팅, 훔치기 판정, 아이템 운반 및 점수 관리 기능을 구현한다.

- 확인한 결과:
  - 경기 단계별 데이터 구조와 GameMode의 단계 전환 로직이 작성된 것을 확인했다.
  - GameState의 경기 단계 및 종료 서버 시간 복제 구조를 확인했다.
  - 마지막 단계 이후 Finished 상태로 변경하는 코드가 반영된 것을 확인했다.

- 미확인 사항:
  - 실제 빌드 성공 여부.
  - DataAsset이 블루프린트 GameMode에 정상적으로 지정되었는지 여부.
  - 실제 멀티플레이 환경에서 클라이언트 간 경기 단계 및 시간 동기화 여부.
  - UI에서 남은 시간이 정상적으로 표시되는지 여부.

- 관련 글 링크: 없음


## [20261108-이희중-02] StealGameMode및 StealGameState 구현

# Yoink 게임 진행 시스템 구현 현황

> **프로젝트:** Yoink
> **엔진 버전:** Unreal Engine 5.6
> **담당 영역:** 게임 규칙, 페이즈 관리, 점수 및 경기 결과 관리
> **문서 목적:** 현재 구현 상태와 향후 작업 계획 공유

---

## 1. 시스템 개요

현재 게임 진행 시스템은 서버가 게임의 전체적인 진행 상태를 관리하고, 클라이언트는 `GameState`를 통해 복제된 정보를 전달받는 구조로 구현하고 있다.

핵심적인 설계 원칙은 다음과 같다.

- 게임의 주요 상태 변경은 서버에서만 수행한다.
- 클라이언트는 `GameState`를 통해 게임 진행 정보를 확인한다.
- 실제 점수는 서버의 `GameMode`에서 관리한다.
- 클라이언트에 공개할 정보는 `GameState`에 저장하고 복제한다.
- 페이즈 타이머는 매초 복제하지 않고 서버 종료 시각을 기준으로 계산한다.
- 게임 밸런스 및 페이즈 시간은 DataAsset을 통해 관리한다.

### 전체 구조

```text
             AYKGameMode
                  |
                  | 상속
                  v
          AYKStealGameMode
                  |
          서버 게임 진행 관리
                  |
          +-------+-------+
          |               |
       페이즈 관리      점수 관리
          |               |
          +-------+-------+
                  |
                  v
           AYKStealGameState
                  |
             정보 복제
                  |
          +-------+-------+
          |               |
       클라이언트 1     클라이언트 2
          |               |
          +-------+-------+
                  |
               HUD (예정)
```

---

## 2. 구현된 클래스

### 2.1. YKTypes

**파일**

- `YKTypes.h`
- `YKTypes.cpp`

게임 전반에서 사용하는 Enum을 정의한다.

| Enum             | 용도       |
| ---------------- | -------- |
| `EYKPhase`       | 게임 진행 단계 |
| `EYKTeam`        | 팀 구분     |
| `EYKItemState`   | 아이템 상태   |
| `EYKMatchResult` | 경기 결과    |

#### EYKPhase

현재 정의된 페이즈는 다음과 같다.

1. `NotStarted`
2. `FirstNight`
3. `FirstDay`
4. `SecondNight`
5. `SecondDay`
6. `ThirdDay`
7. `ThirdNight`
8. `Finished`

#### EYKTeam

- `Team0`
- `Team1`

#### EYKItemState

- `Idle`
- `BeingStolen`
- `Carried`
- `Deposited`

#### EYKMatchResult

- `Undecided`
- `Team0Win`
- `Team1Win`
- `Draw`

---

### 2.2. YKStealPhaseData

**파일**

- `YKStealPhaseData.h`
- `YKStealPhaseData.cpp`

게임의 페이즈 순서와 진행 시간을 관리하는 DataAsset이다.

#### FStealPhaseInfo

| 변수         | 타입         | 설명           |
| ---------- | ---------- | ------------ |
| `Phase`    | `EYKPhase` | 해당 페이즈       |
| `Duration` | `float`    | 페이즈 진행 시간(초) |

#### UYKStealPhaseData

```cpp
TArray<FStealPhaseInfo> PhaseList;
```

DataAsset 내부의 배열에 페이즈 순서와 지속 시간을 설정한다.

이를 통해 C++ 코드를 수정하지 않고도 페이즈 구성과 시간을 변경할 수 있다.

---

### 2.3. YKStealGameState

**파일**

- `YKStealGameState.h`
- `YKStealGameState.cpp`

클라이언트와 서버가 공유해야 하는 게임 진행 정보를 관리한다.

#### 주요 변수

| 변수                            | 타입               | 설명              |
| ----------------------------- | ---------------- | --------------- |
| `CurrentPhase`                | `EYKPhase`       | 현재 진행 중인 페이즈    |
| `PhaseEndServerTime`          | `float`          | 페이즈 종료 예정 서버 시간 |
| `PublicScores`                | `TArray<int32>`  | 팀별 공개 점수        |
| `RemainingHighValueItemCount` | `int32`          | 남은 고가치 아이템 수    |
| `MatchResult`                 | `EYKMatchResult` | 경기 결과           |

#### 주요 함수

| 함수                                 | 설명              |
| ---------------------------------- | --------------- |
| `GetCurrentPhase()`                | 현재 페이즈 반환       |
| `GetPhaseEndServerTime()`          | 페이즈 종료 서버 시간 반환 |
| `GetPublicScores()`                | 공개 점수 반환        |
| `GetRemainingHighValueItemCount()` | 남은 고가치 아이템 수 반환 |
| `GetRemainingPhaseTime()`          | 남은 페이즈 시간 계산    |
| `GetMatchResult()`                 | 경기 결과 반환        |
| `SetPhaseState()`                  | 페이즈 및 종료 시간 설정  |
| `SetPublicScores()`                | 공개 점수 갱신        |
| `SetRemainingHighValueItemCount()` | 남은 고가치 아이템 수 갱신 |
| `SetMatchResult()`                 | 경기 결과 설정        |

#### 네트워크 복제

현재 모든 주요 게임 상태 변수에 복제가 설정되어 있다.

`CurrentPhase`와 `PhaseEndServerTime`에는 `RepNotify`가 적용되어 있다.

- `OnRep_CurrentPhase()`
- `OnRep_PhaseEndServerTime()`

두 함수는 현재 상태 변경을 로그로 출력한다.

**참고:**

- `OnRep` 함수는 복제된 값이 클라이언트에서 갱신될 때 호출된다.
- 서버에서는 `OnRep`가 자동으로 호출되지 않는다.
- 나머지 변수는 일반 Replication으로 설정되어 있다.

#### 남은 시간 계산 방식

남은 시간을 매초 서버에서 계산하고 복제하는 방식은 사용하지 않는다.

```cpp
RemainingTime =
    PhaseEndServerTime - GetServerWorldTimeSeconds();
```

실제 구현에서는 음수가 되지 않도록 `FMath::Max()`를 사용한다.

따라서 클라이언트에서도 서버 시간을 기준으로 남은 시간을 계산할 수 있다.

---

### 2.4. YKStealGameMode

**파일**

- `YKStealGameMode.h`
- `YKStealGameMode.cpp`

게임의 실제 진행과 점수 및 승패 판정을 담당한다.

`AYKGameMode`를 상속하며, 생성자에서 `AYKStealGameState`를 사용하도록 설정되어 있다.

#### 주요 변수

| 변수                  | 타입                   | 설명                |
| ------------------- | -------------------- | ----------------- |
| `TeamScores`        | `TArray<int32>`      | 서버에서 관리하는 실제 팀 점수 |
| `bIsMatchFinished`  | `bool`               | 경기 종료 여부          |
| `PhaseData`         | `UYKStealPhaseData*` | 페이즈 설정 DataAsset  |
| `CurrentPhaseIndex` | `int32`              | 현재 페이즈 배열 인덱스     |
| `PhaseTimerHandle`  | `FTimerHandle`       | 페이즈 전환 타이머        |

#### 주요 함수

| 함수                    | 설명                   |
| --------------------- | -------------------- |
| `StartPlay()`         | 게임 시작 시 페이즈 진행 시작    |
| `ValidatePhaseData()` | 페이즈 데이터 유효성 검사       |
| `StartPhase()`        | 지정된 페이즈 시작           |
| `AdvancePhase()`      | 다음 페이즈로 전환           |
| `AddTeamScore()`      | 서버 팀 점수 증가           |
| `PublishScores()`     | 실제 점수를 GameState에 공개 |
| `FinishMatch()`       | 경기 종료 및 승자 판정        |

#### 페이즈 진행 과정

```text
StartPlay()
    |
    v
ValidatePhaseData()
    |
    v
StartPhase(0)
    |
    v
현재 페이즈 및 종료 시간 설정
    |
    v
타이머 실행
    |
    v
AdvancePhase()
    |
    +---- 다음 페이즈 존재 ----> StartPhase()
    |
    +---- 다음 페이즈 없음 ----> FinishMatch()
```

#### 점수 관리 방식

실제 점수는 서버의 `TeamScores` 배열에서 관리한다.

```cpp
TeamScores[0] // Team0 점수
TeamScores[1] // Team1 점수
```

`AddTeamScore()`를 통해 점수를 증가시키며, `PublishScores()`를 호출하면 `GameState`의 `PublicScores`에 반영된다.

현재 점수 증가와 공개 기능은 구현되어 있지만, 실제 아이템 보관 로직과 연결되지는 않았다.

#### 경기 종료 및 승자 판정

`FinishMatch()`에서 다음 작업을 수행한다.

1. 중복 종료 방지
2. 최종 점수 공개
3. 팀별 점수 비교
4. 승리 팀 또는 무승부 판정
5. `MatchResult` 설정
6. 현재 페이즈를 `Finished`로 변경

---

## 3. 현재 구현 상태

| 기능                           | 상태    | 비고                |
| ---------------------------- | ----- | ----------------- |
| 게임 진행 Enum                   | 완료    | `YKTypes`         |
| 팀 구분 Enum                    | 완료    | `EYKTeam`         |
| 아이템 상태 Enum                  | 완료    | `EYKItemState`    |
| 경기 결과 Enum                   | 완료    | `EYKMatchResult`  |
| 페이즈 DataAsset                | 완료    | 페이즈 순서 및 시간 설정    |
| 페이즈 데이터 검증                   | 완료    | 누락 및 잘못된 데이터 검사   |
| 페이즈 자동 전환                    | 코드 구현 | 런타임 테스트 필요        |
| 페이즈 종료 시간 관리                 | 코드 구현 | 런타임 테스트 필요        |
| GameState 복제                 | 코드 구현 | 멀티플레이 테스트 필요      |
| 남은 시간 계산                     | 완료    | 서버 시간 기준          |
| CurrentPhase RepNotify       | 완료    | 현재 로그 출력          |
| PhaseEndServerTime RepNotify | 완료    | 현재 로그 출력          |
| 서버 팀 점수 관리                   | 완료    | `TeamScores`      |
| 공개 점수 갱신                     | 완료    | `PublishScores()` |
| 경기 종료 및 승자 판정                | 코드 구현 | 런타임 테스트 필요        |
| 아이템 보관과 점수 연동                | 미구현   | 아이템 시스템과 연결 필요    |
| 고가치 아이템 수 관리                 | 부분 구현 | 변수와 Setter만 존재    |
| HUD 연동                       | 미구현   | 추후 진행             |
| 중간 점수 공개 시점                  | 미정    | 게임 규칙 확정 필요       |

※ '완료'는 해당 코드 구현이 끝났다는 의미이며, 전체 멀티플레이 환경에서 검증이 끝났다는 의미는 아니다.

---

## 4. 팀원별 시스템 연동 지점

각 담당 시스템과의 연동은 다음과 같이 진행할 예정이다.

| 담당       | 담당 시스템                | 연동 내용                  |
| -------- | --------------------- | ---------------------- |
| 게임 진행 담당 | GameMode / GameState  | 페이즈, 점수, 경기 결과 관리      |
| 윤재       | 경찰 AI / Behavior Tree | 페이즈에 따른 AI 활성화 및 행동 제어 |
| 준석       | Character / 운반 시스템    | 아이템 운반 및 캐릭터 상태 연동     |
| 누리       | 네트워크 / 로비 / 세션        | 멀티플레이 환경 및 서버 연결       |
| 소리       | 맵 / 아이템 / 순찰 위치       | 아이템 배치 및 보관 지점 연동      |

### 주요 연동 예정 사항

**1. 아이템 보관과 점수 연동**

```text
플레이어가 아이템 획득
        |
        v
아이템 운반
        |
        v
보관 지점에 아이템 전달
        |
        v
서버에서 보관 성공 확인
        |
        v
AYKStealGameMode
        |
        v
AddTeamScore()
        |
        v
TeamScores 갱신
        |
        v
PublishScores()
        |
        v
AYKStealGameState
```

실제 아이템 보관 판정과 운반 상태는 해당 시스템에서 처리하고, 보관 성공이 확인되면 GameMode에 점수 증가를 요청하는 구조를 계획하고 있다.

**2. 경찰 AI 연동**

페이즈 변경을 기준으로 경찰 AI의 활성화 여부나 행동 패턴을 제어할 수 있다.

이를 위해 `CurrentPhase`를 활용할 수 있다.

**3. HUD 연동**

GameState에 복제된 정보를 기반으로 다음 UI를 구현할 예정이다.

- 현재 페이즈 표시
- 남은 시간 표시
- 팀별 공개 점수 표시
- 남은 고가치 아이템 수 표시
- 경기 결과 표시

---

## 5. 앞으로 진행할 작업

### 1단계. 페이즈 시스템 런타임 테스트

- [ ] PhaseData DataAsset 생성
- [ ] 페이즈 순서 및 시간 설정
- [ ] GameMode 블루프린트에 PhaseData 연결
- [ ] 테스트 맵에 GameMode 적용
- [ ] 2인 멀티플레이 테스트
- [ ] 서버와 클라이언트의 페이즈 동기화 확인
- [ ] RepNotify 로그 확인
- [ ] 마지막 페이즈 종료 및 승자 판정 확인

### 2단계. 아이템 보관과 점수 연동

- [ ] 기존 아이템 클래스 구조 확인
- [ ] 보관 지점 클래스 구조 확인
- [ ] 아이템 보관 성공 판정 확인
- [ ] 보관 성공 시 팀 점수 증가
- [ ] 점수 공개 시점 결정
- [ ] 공개 점수 복제 확인

### 3단계. 고가치 아이템 관리

- [ ] 고가치 아이템 구분 기준 확정
- [ ] 아이템 획득 또는 보관 시 카운트 변경 조건 결정
- [ ] 남은 고가치 아이템 수를 GameState에 반영
- [ ] 멀티플레이 복제 확인

### 4단계. HUD 연동

- [ ] 현재 페이즈 표시
- [ ] 남은 시간 표시
- [ ] 팀별 점수 표시
- [ ] 남은 고가치 아이템 수 표시
- [ ] 경기 종료 결과 표시

---

## 6. 설계상 주의사항

### 서버 권한

점수 증가, 페이즈 변경, 경기 종료 등의 주요 로직은 서버에서만 실행해야 한다.

클라이언트가 직접 점수를 변경하거나 경기 상태를 결정해서는 안 된다.

### GameMode와 GameState의 역할 구분

| GameMode       | GameState           |
| -------------- | ------------------- |
| 서버 전용 게임 규칙 관리 | 서버 및 클라이언트가 공유하는 상태 |
| 실제 점수 관리       | 공개 점수 보관            |
| 페이즈 전환 결정      | 현재 페이즈 복제           |
| 승자 판정          | 경기 결과 복제            |
| 타이머 실행         | 페이즈 종료 서버 시간 보관     |

### 타이머 복제

남은 시간을 매초 복제하는 방식은 사용하지 않는다.

서버의 종료 예정 시각을 복제하고 클라이언트가 자신의 서버 시간 기준으로 남은 시간을 계산한다.

이를 통해 불필요한 네트워크 업데이트를 줄일 수 있다.

---

## 7. 현재 결론

현재 게임 진행 시스템의 기본 구조는 구현되어 있다.

- 페이즈 순서 및 시간 관리
- 서버 중심 게임 진행
- GameState를 통한 상태 복제
- 서버 팀 점수 관리
- 공개 점수 갱신
- 경기 종료 및 승자 판정

다만 아직 실제 멀티플레이 환경에서의 검증과 아이템 시스템 연동은 진행되지 않았다.

