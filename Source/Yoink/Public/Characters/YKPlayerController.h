#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/YKDataTables.h"
#include "Core/YKPlayerState.h"
#include "YKPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
//HUD희중
class UUserWidget;
class UYKStealHUDWidget;
class UYKDayPhaseWidget;
class UYKMatchIntroWidget;
class AYKStealGameState;
class UYKLobbyWidget;
class UYKResultWidget;
class UYKPauseMenuWidget;
class UYKConnectionFailureWidget;
class USoundBase;
class UAudioComponent;
class UTexture2D;
class UYKVoiceIndicatorWidget;
class UYKStealItemHUDWidget;
//페이즈 입력잠금 희중
class AYKStealGameState;

//입력을 받아 담당 기능으로 요청을 넘기는 기반 클래스임
UCLASS()
class YOINK_API AYKPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	//입력 에셋의 기본 참조를 연결해 BP 수동 지정을 생략할 수 있게 함
	AYKPlayerController();

	//상호작용 키를 누르고 있는 시간이며 단위는 초임. 누르고 있지 않으면 음수임
	float GetInteractHeldSeconds() const;
	float GetInteractTapSeconds() const { return InteractTapSeconds; }

private:

	//소유 클라이언트의 카메라 상하 제한과 입력 매핑을 설정함
	virtual void BeginPlay() override;


	//스폰 회전 설정이 끝난 뒤 첫 시점 갱신에서 기본 Pitch를 적용함
	virtual void UpdateRotation(float InDeltaTime) override;

	//컨트롤러 종료 시 자신이 사용한 입력 매핑을 해제함
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//이동·시점·달리기·점프·공격 액션을 C++ 처리 함수에 연결함
	virtual void SetupInputComponent() override;

	//시점의 좌우 방향을 기준으로 소유한 폰에 이동 입력을 전달함
	void Move(const FInputActionValue& Value);
	void StopMove();

	//마우스의 두 축 값을 컨트롤러 시점 회전에 전달함
	void Look(const FInputActionValue& Value);

	void StartSprint();
	void StopSprint();
	void StartJump();
	void Dash();
	void StopJump();
	void Attack();
	void Interact();
	void InteractReleased();
	void InteractHoldStarted();

	//이 시간보다 짧게 누르면 내려놓기, 길게 누르면 줍기나 먹기로 봄. 단위는 초
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Input", meta = (ClampMin = "0.05"))
	float InteractTapSeconds = 0.4f;

	FTimerHandle InteractHoldTimer;
	double InteractPressTime = -1.0;

	//키를 누른 채 아이템 범위에 들어오면 줍기를 다시 요청함. 한 번 누르는 동안 줍기나 먹기는 한 번만 시작함
	void UpdateInteractRetry();
	FTimerHandle InteractRetryTimer;
	TWeakObjectPtr<AActor> LastInteractCandidate;
	bool bInteractProgressBegan = false;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> InteractAction;

	//키는 IMC_Player에서 정함
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> DashAction;

	//미믹 설치 입력을 캐릭터의 서버 요청으로 넘김
	void OpenTrapWheel();
	void ConfirmTrapWheel();
	void CloseTrapWheel();
public:
	//짧은 안내 문구를 화면 가운데 아래에 띄움(원판 경고, 아군 미믹 등)
	void ShowTrapNotice(const FText& Text);
private:
	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> TrapWheelAction;
	UPROPERTY(EditDefaultsOnly, Category="Trap")
	TSubclassOf<class UYKTrapWheelWidget> TrapWheelClass;
	UPROPERTY(Transient)
	TObjectPtr<class UYKTrapWheelWidget> TrapWheel;
	//아지트 밖에서 G를 눌렀을 때 띄우는 짧은 안내 문구(같은 위젯 클래스를 안내 모드로 씀)
	UPROPERTY(Transient)
	TObjectPtr<class UYKTrapWheelWidget> TrapNotice;
	//같은 안내가 연달아 다시 뜨지 않게 마지막 안내와 시각을 기억함
	FText LastNoticeText;
	double LastNoticeTime = -10.0;
	//벽에 붙은 동안 붙기·놓기에 쓰는 키 축. -1 없음, 0 A/D, 1 W/S. 떨어질 때까지 유지함
	int8 WallKeyAxis = -1;
	TWeakObjectPtr<APawn> WheelPawn;


	UFUNCTION(Server, Reliable)
	void CTS_DebugRagdoll();

	//[테스트] 콘솔에서 YKApplyStatus Frozen 처럼 입력하면 앞에 있는 가장 가까운 플레이어(없으면 나)에게 상태이상을 검
	UFUNCTION(Exec)
	void YKApplyStatus(const FString& StatusName);

	UFUNCTION(Server, Reliable)
	void CTS_DebugApplyStatus(EYKStatusEffect Status, bool bSimulateStunGun);

	//[테스트] 콘솔에서 YKApplyTrap BearTrap 또는 YKApplyTrap StickyTrap. 앞 4m 안의 가장 가까운 플레이어(없으면 나)에게 덫 효과를 검
	UFUNCTION(Exec)
	void YKApplyTrap(const FString& TrapName);

	UFUNCTION(Server, Reliable)
	void CTS_DebugApplyTrap(bool bBearTrap);

	UPROPERTY(EditDefaultsOnly, Category = "Input|Debug")
	TSoftObjectPtr<UInputAction> DebugRagdollAction;


	//같은 폰의 조종 확인이 재전송되어도 시점 초기화를 반복하지 않음
	TWeakObjectPtr<APawn> CameraInitializedPawn;

	//C++에서 기본 매핑을 연결하며 필요하면 BP에서 교체할 수 있음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> PlayerMappingContext;

	//X는 좌우, Y는 앞뒤 이동 입력임
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;

	//X는 좌우, Y는 상하 시점 입력임
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> AttackAction;

//HUD희중
private:
	// HUD 위젯 클래스(아이템전용)
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> StealItemHUDClass;

	// 생성된 HUD 인스턴스(아이템전용)
	UPROPERTY()
	TObjectPtr<UUserWidget> StealItemHUD;

	// HUD 위젯 클래스(클라이언트)
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKStealHUDWidget> StealHUDClass;

	// 생성된 HUD 인스턴스(클라이언트)
	UPROPERTY()
	TObjectPtr<UYKStealHUDWidget> StealHUD;

	// 낮 페이즈 UI 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKDayPhaseWidget> DayPhaseWidgetClass;

	// 생성된 낮 페이즈 UI
	UPROPERTY()
	TObjectPtr<UYKDayPhaseWidget> DayPhaseWidget;

	// 클라이언트 HUD 생성 함수
	void CreateStealHUD();

    UPROPERTY(EditDefaultsOnly, Category = "UI|Match Intro")
    TSubclassOf<UYKMatchIntroWidget> MatchIntroWidgetClass;

    UPROPERTY(Transient)
    TObjectPtr<UYKMatchIntroWidget> MatchIntroWidget;

    TWeakObjectPtr<AYKStealGameState> MatchIntroAttemptedState;
    void TryShowMatchIntro(AYKStealGameState* StealGameState);
    bool RemoveMatchIntro();

    // Track the phase input lock independently of pause and other UI.
    bool bPhaseMovementLockApplied = false;

	// 로비 UI 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKLobbyWidget> LobbyWidgetClass;

	// 생성된 로비 UI
	UPROPERTY()
	TObjectPtr<UYKLobbyWidget> LobbyWidget;

	// 경기 결과 UI 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKResultWidget> ResultWidgetClass;

	// 생성된 경기 결과 UI
	UPROPERTY()
	TObjectPtr<UYKResultWidget> ResultWidget;

	// 경기 결과 UI 생성
	void CreateResultWidget();

	// 페이즈 변경 이벤트 처리
	UFUNCTION()
	void HandleStealPhaseChanged();

	// ESC 메뉴 UI
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKPauseMenuWidget> PauseMenuWidgetClass;

	UPROPERTY()
	TObjectPtr<UYKPauseMenuWidget> PauseMenuWidget;

	// ESC 메뉴 열림 상태
	bool bPauseMenuOpen = false;

	// ESC 입력 처리
	void HandleEscapePressed();

	// ESC 메뉴 열기 및 닫기
	void OpenPauseMenu();
	void ClosePauseMenu();

	//누리 서버: 키보드 포커스를 이 플레이어의 게임 화면으로 옮김. GameAndUI는 포커스를 안 옮겨서 로비 입장 직후 클릭해야 WASD가 먹던 문제
	void FocusOwnGameViewport();

	// ESC 메뉴 이벤트
	UFUNCTION()
	void HandlePauseMenuResume();

	UFUNCTION()
	void HandlePauseMenuLeave();

	// 연결 실패 UI 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKConnectionFailureWidget> ConnectionFailureWidgetClass;

	// 생성된 연결 실패 UI
	UPROPERTY()
	TObjectPtr<UYKConnectionFailureWidget> ConnectionFailureWidget;

	// 연결 실패 메시지 수신
	UFUNCTION()
	void HandleConnectionFailure(const FString& Reason);

	// 메인 메뉴 이동 버튼 처리
	UFUNCTION()
	void HandleConnectionFailureMainMenu();

	// Seamless Travel 완료 후 경기 UI 초기화 시도
	virtual void PostSeamlessTravel() override;

public:

	// 경기 UI 초기화. GameState와 Controller 중 나중에 준비된 쪽에서 호출함
	void InitializeStealUI();

	// E 키 아이템 획득 안내 표시 / 숨김
	void SetPickupPromptVisible(bool bVisible);

	// G 키 아이템 생성 안내 표시 / 숨김
	void SetGeneratePromptVisible(bool bVisible);

	// 낮 페이즈 작전 선택 요청
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void CTS_SelectStrategy(EYKStrategy NewStrategy);


	// 경기 종료 후 로비 복귀 요청
	UFUNCTION(Server, Reliable)
	void CTS_ReturnToLobby();

//페이즈입력잠금 희중
private:
	// GameState 입력 잠금 이벤트 처리
	void BindStealGameState();

	// 입력 잠금 상태 변경 시 호출
	UFUNCTION()
	void HandleGameplayInputLockChanged();

	// 현재 게임 입력 잠금 여부 확인
	bool IsGameplayInputLocked() const;

	// 입력 잠금 상태 적용
	void ApplyGameplayInputLock(bool bLocked);

//누리 서버
	public:
		//로비에서 준비 상태를 서버에 요청
		UFUNCTION(Server, Reliable)
		void CTS_ChangeReady(bool bNewReady);

		//방장이 게임 시작을 서버에 요청함. 인원과 준비를 확인한 뒤 경기 맵으로 이동
		UFUNCTION(Server, Reliable)
		void CTS_StartMatch();

		//로비 채팅 한 줄을 서버에 보냄. 서버가 로비 GameState로 모두에게 뿌림 (경기 중엔 무시)
		UFUNCTION(Server, Reliable)
		void CTS_SendChatMessage(const FString& Message);

		//지금 말하는 채널을 서버에 알림. 팀 대화면 서버가 상대 팀 쪽에서 내 목소리를 막음
		UFUNCTION(Server, Reliable)
		void CTS_ChangeVoiceChannel(EYKVoiceChannel NewVoiceChannel);

		//설정 화면용. 항상 켜기면 키를 안 눌러도 AlwaysOnChannel로 계속 말함 (false면 누르고 말하기)
		UFUNCTION(BlueprintCallable, Category = "Voice")
		void ChangeVoiceMode(bool bNewAlwaysOn, EYKVoiceChannel NewAlwaysOnChannel);

	private:
		//준비 임시 키 입력
		void ToggleReady();

		//Enter: 로비 채팅 입력칸으로 포커스 이동 (로비 위젯이 없으면 아무것도 안 함)
		void FocusLobbyChat();

		//경기 음악: 낮(작전) = 작전 BGM, 밤 = 기본 BGM → 남은 시간이 MatchTenseSeconds 이하면 긴박 BGM, 밤이 끝나면 종소리 한 번, 결과 화면 = 결과 BGM
		//각 클라가 복제된 페이즈/끝나는 시간으로 직접 판단 (서버 일 없음). BP_YKPlayerController Class Defaults에서 소리 지정
		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		TObjectPtr<USoundBase> MatchStrategyBGM;

		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		TObjectPtr<USoundBase> MatchNightBGM;

		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		TObjectPtr<USoundBase> MatchTenseBGM;

		//밤이 0초가 될 때 한 번만 울림 (반복 X)
		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		TObjectPtr<USoundBase> MatchEndBell;

		//경기 끝 결과 화면 BGM
		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		TObjectPtr<USoundBase> MatchResultBGM;

		UPROPERTY(EditDefaultsOnly, Category = "Match Music")
		float MatchTenseSeconds = 20.0f;

		void UpdateMatchMusic();

		UPROPERTY()
		TObjectPtr<UAudioComponent> MatchMusicComponent;

		//지금 틀고 있는 곡 (같은 곡이면 다시 틀지 않음)
		UPROPERTY()
		TObjectPtr<USoundBase> CurrentMatchMusic;

		bool bWasNight = false;

		FTimerHandle MatchMusicTimer;

		//보이스 표시: 내 목소리가 실제로 나가면 이 아이콘, 다른 사람이 말하면 이름 (엔진 OnPlayerTalkingStateChanged 신호)
		UPROPERTY(EditDefaultsOnly, Category = "Voice UI")
		TObjectPtr<UTexture2D> VoiceMicOnTexture;

		UPROPERTY()
		TObjectPtr<UYKVoiceIndicatorWidget> VoiceIndicatorWidget;

		void OnPlayerTalkingStateChanged(TSharedRef<const FUniqueNetId> TalkerId, bool bIsTalking);

		//맵이 바뀌면 화면 위젯이 지워져서, 신호가 올 때 없으면 다시 띄움
		void ShowVoiceIndicator();

		FDelegateHandle TalkingStateChangedHandle;

		bool bLocalVoiceTalking = false;

		//말하는 사람: 네트워크 ID 문자열 → 이름
		TMap<FString, FString> RemoteTalkerNames;

		//V를 누르는 동안 전체, B를 누르는 동안 팀 대화
		void StartAllVoice();
		void StartTeamVoice();
		void StartVoice(EYKVoiceChannel NewVoiceChannel);

		//키를 떼면 말을 멈춤. 항상 켜기면 설정한 채널로 돌아감
		void StopVoice();

		//서버가 접속, 맵 이동 때마다 보내는 "보이스 시작 상태". 저장된 설정이 항상 켜기면 여기서 켬
		virtual void ClientEnableNetworkVoice_Implementation(bool bEnable) override;

		//누리 서버: 맵 이동 직전에 다른 사람 목소리 재생 컴포넌트를 정리함. 안 하면 옛 월드가 지워진 뒤 오디오 스레드가 터짐
		virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;

		//항상 켜기 모드인지 (설정 화면에서 바꿈)
		UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voice", meta = (AllowPrivateAccess = "true"))
		bool bAlwaysOnVoice = false;

		//항상 켜기일 때 키를 안 누르면 켜져 있을 채널
		UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voice", meta = (AllowPrivateAccess = "true"))
		EYKVoiceChannel AlwaysOnVoiceChannel = EYKVoiceChannel::Team;
};
