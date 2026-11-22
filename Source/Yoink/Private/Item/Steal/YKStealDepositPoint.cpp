// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/Steal/YKStealDepositPoint.h"
#include "Components/BoxComponent.h"
#include "Item/YKBaseItem.h"
#include "Core/Steal/YKStealGameMode.h"
#include "Components/YKCarryComponent.h"
#include "Core/YKTypes.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Characters/YKPlayerController.h"
#include "Core/YKPlayerState.h"

// Sets default values
AYKStealDepositPoint::AYKStealDepositPoint()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    PrimaryActorTick.bCanEverTick = false;

    // 네트워크 복제 설정
    bReplicates = true;

    // 충돌 컴포넌트 생성
    DepositCollision =
        CreateDefaultSubobject<UBoxComponent>(TEXT("DepositCollision"));

    RootComponent = DepositCollision;

    // 충돌 크기 설정
    DepositCollision->SetBoxExtent(FVector(150.0f, 150.0f, 100.0f));

    // 충돌 설정
    DepositCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    DepositCollision->SetCollisionObjectType(ECC_WorldDynamic);
    DepositCollision->SetCollisionResponseToAllChannels(ECR_Ignore);

    // 월드 아이템과 Overlap
    DepositCollision->SetCollisionResponseToChannel(
        ECC_WorldDynamic,
        ECR_Overlap
    );

    // 플레이어와 Overlap
    DepositCollision->SetCollisionResponseToChannel(
        ECC_Pawn,
        ECR_Overlap
    );

    // Overlap 이벤트 활성화
    DepositCollision->SetGenerateOverlapEvents(true);

    // Overlap 이벤트 등록
    /*DepositCollision->OnComponentBeginOverlap.AddDynamic(
        this,
        &AYKStealDepositPoint::OnDepositOverlap
    );*/

    // 아이템 진입 이벤트
    DepositCollision->OnComponentBeginOverlap.AddDynamic(
        this,
        &AYKStealDepositPoint::OnItemBeginOverlap
    );

    // 아이템 이탈 이벤트
    DepositCollision->OnComponentEndOverlap.AddDynamic(
        this,
        &AYKStealDepositPoint::OnItemEndOverlap
    );

}

// Called when the game starts or when spawned
void AYKStealDepositPoint::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void AYKStealDepositPoint::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void AYKStealDepositPoint::TryScoreItemIfOverlapping(AYKBaseItem* Item)
{ // 서버에서만 점수 판정
    if (!HasAuthority() || !bCanDeposit || !IsValid(Item))
    {
        return;
    }

    // 충돌 컴포넌트 유효성 검사
    if (!IsValid(DepositCollision.Get()) ||
        !IsValid(Item->InteractionCollision.Get()))
    {
        return;
    }

    // 실제로 두 충돌 영역이 겹쳐 있는지 확인
    if (!DepositCollision->IsOverlappingComponent(
        Item->InteractionCollision.Get()))
    {
        return;
    }

    // 운반 중인 아이템은 점수에 반영하지 않음
    if (Item->ItemState != EYKItemState::Dropped &&
        Item->ItemState != EYKItemState::Deposited)
    {
        return;
    }

    // 이미 점수에 반영된 아이템이면 중복 처리하지 않음
    if (ScoredItems.Contains(Item))
    {
        return;
    }

    // 게임 모드 확인
    AYKStealGameMode* StealGameMode =
        Cast<AYKStealGameMode>(GetWorld()->GetAuthGameMode());

    if (!IsValid(StealGameMode))
    {
        UE_LOG(LogTemp, Error, TEXT("[Deposit] StealGameMode Missing"));
        return;
    }

    const int32 ItemValue = Item->GetCurrentItemValue();

    if (ItemValue <= 0)
    {
        //미믹·다 쓴 무기처럼 원래 0점인 아이템도 있어서 경고 대신 Verbose로 남김
        UE_LOG(LogTemp, Verbose, TEXT("[Deposit] Zero Item Value: %s"), *Item->GetName());
        return;
    }

    // 점수 반영 전에 아이템 상태 변경
    if (Item->ItemState == EYKItemState::Dropped)
    {
        if (!Item->DepositItem(DepositTeamID))
        {
            return;
        }
    }

    const EYKTeam DepositTeam =
        static_cast<EYKTeam>(DepositTeamID);

    // 중복 점수 방지
    //입금 때 더한 값을 기록해 출금 때 같은 금액을 뺌
    ScoredItems.Add(Item, ItemValue);

    // 점수 추가
    StealGameMode->AddTeamScore(DepositTeam, ItemValue);
    StealGameMode->PublishScores();

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("[Deposit] Score Added! Item: %s / Team: %d / Value: +%d"),
        *Item->GetName(),
        DepositTeamID,
        ItemValue
    );

    // 개인 통계 기록
    AYKStealGameState* StealGameState =
        GetWorld()->GetGameState<AYKStealGameState>();

    if (IsValid(StealGameState))
    {
        StealGameState->AddPlayerStolenValue(
            Item->GetLastCarrierPlayerState(),
            ItemValue
        );
    }
}

//void AYKStealDepositPoint::OnDepositOverlap(
//    UPrimitiveComponent* OverlappedComponent,
//    AActor* OtherActor,
//    UPrimitiveComponent* OtherComp,
//    int32 OtherBodyIndex,
//    bool bFromSweep,
//    const FHitResult& SweepResult
//)
//{
//    // 서버에서만 처리
//    if (!HasAuthority())
//    {
//        return;
//    }
//
//    if (!bCanDeposit || !IsValid(OtherActor))
//    {
//        return;
//    }
//
//    // 팀 ID 확인
//    if (DepositTeamID < 0 || DepositTeamID > 1)
//    {
//        UE_LOG(LogTemp, Warning,
//            TEXT("Invalid Deposit Team ID: %d"), DepositTeamID);
//        return;
//    }
//
//    // 진입한 액터가 플레이어 캐릭터인지 확인
//    AYKPlayerCharacter* Character = Cast<AYKPlayerCharacter>(OtherActor);
//
//    if (!IsValid(Character))
//    {
//        return;
//    }
//
//    // 캐릭터의 CarryComponent 가져오기
//    UYKCarryComponent* CarryComponent =
//        Character->FindComponentByClass<UYKCarryComponent>();
//
//    if (!IsValid(CarryComponent))
//    {
//        return;
//    }
//
//    // GameMode 확인
//    AYKStealGameMode* StealGameMode =
//        Cast<AYKStealGameMode>(GetWorld()->GetAuthGameMode());
//
//    if (!IsValid(StealGameMode))
//    {
//        UE_LOG(LogTemp, Error, TEXT("StealGameMode is missing."));
//        return;
//    }
//
//    // 아이템 반납
//    int32 DepositedValue = 0;
//
//    const bool bDepositSuccess =
//        CarryComponent->DepositCarriedItem(
//            DepositTeamID,
//            DepositedValue
//        );
//
//    if (!bDepositSuccess)
//    {
//        return;
//    }
//
//    // 반납 구역의 팀에 점수 지급
//    const EYKTeam DepositTeam =
//        static_cast<EYKTeam>(DepositTeamID);
//
//    StealGameMode->AddTeamScore(
//        DepositTeam,
//        DepositedValue
//    );
//
//    // GameState에 점수 반영
//    StealGameMode->PublishScores();
//
//    UE_LOG(
//        LogTemp,
//        Log,
//        TEXT("Item Deposited! Character: %s, Team: %d, Score: %d"),
//        *Character->GetName(),
//        DepositTeamID,
//        DepositedValue
//    );
//}

void AYKStealDepositPoint::OnItemBeginOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult
)
{
    if (!IsValid(OtherActor))
    {
        return;
    }

    // =====================================
    // 플레이어 진입 처리
    // =====================================

    if (AYKPlayerCharacter* Character = Cast<AYKPlayerCharacter>(OtherActor))
    {
        // 로컬 플레이어만 UI 처리
        if (!Character->IsLocallyControlled())
        {
            return;
        }

        const AYKPlayerState* PlayerState =
            Character->GetPlayerState<AYKPlayerState>();

        if (!PlayerState || PlayerState->GetTeamId() == EYKTeam::None)
        {
            return;
        }

        // 아군 DepositPoint인지 확인
        if (static_cast<int32>(PlayerState->GetTeamId()) != DepositTeamID)
        {
            return;
        }

        // G 키 안내 표시
        if (AYKPlayerController* PC =
            Cast<AYKPlayerController>(Character->GetController()))
        {
            PC->SetGeneratePromptVisible(true);
        }

        return;
    }

    // =====================================
    // 기존 아이템 점수 처리
    // =====================================

    AYKBaseItem* Item = Cast<AYKBaseItem>(OtherActor);

    if (!IsValid(Item))
    {
        return;
    }

    TryScoreItemIfOverlapping(Item);
}

void AYKStealDepositPoint::OnItemEndOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex
)
{
    if (!IsValid(OtherActor))
    {
        return;
    }

    // =====================================
    // 플레이어 이탈 처리
    // =====================================

    if (AYKPlayerCharacter* Character = Cast<AYKPlayerCharacter>(OtherActor))
    {
        if (!Character->IsLocallyControlled())
        {
            return;
        }

        const AYKPlayerState* PlayerState =
            Character->GetPlayerState<AYKPlayerState>();

        if (!PlayerState || PlayerState->GetTeamId() == EYKTeam::None)
        {
            return;
        }

        // 아군 DepositPoint에서 나간 경우에만 숨김
        if (static_cast<int32>(PlayerState->GetTeamId()) != DepositTeamID)
        {
            return;
        }

        if (AYKPlayerController* PC =
            Cast<AYKPlayerController>(Character->GetController()))
        {
            PC->SetGeneratePromptVisible(false);
        }

        return;
    }

    // =====================================
    // 기존 아이템 점수 처리
    // 서버에서만 실행
    // =====================================

    if (!HasAuthority())
    {
        return;
    }

    AYKBaseItem* Item = Cast<AYKBaseItem>(OtherActor);

    if (!IsValid(Item))
    {
        return;
    }

    // 메시만 나간 경우에는 실제 줍기 구체가 박스 안에 있는지 확인함
    if (!IsValid(DepositCollision.Get()) ||
        !IsValid(Item->InteractionCollision.Get()) ||
        DepositCollision->IsOverlappingComponent(Item->InteractionCollision.Get()))
    {
        return;
    }

    AYKStealGameMode* StealGameMode =
        Cast<AYKStealGameMode>(GetWorld()->GetAuthGameMode());

    if (!IsValid(StealGameMode))
    {
        return;
    }

    // 점수에 반영되지 않은 아이템이면 무시
    int32 ItemValue = 0;

    if (!ScoredItems.RemoveAndCopyValue(Item, ItemValue))
    {
        return;
    }

    const EYKTeam DepositTeam =
        static_cast<EYKTeam>(DepositTeamID);

    // 점수 차감
    StealGameMode->AddTeamScore(DepositTeam, -ItemValue);

    StealGameMode->PublishScores();

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Item Left DepositBox: %s / Score: -%d"),
        *Item->GetName(),
        ItemValue
    );
}