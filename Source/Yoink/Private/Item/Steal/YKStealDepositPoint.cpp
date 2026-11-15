// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/Steal/YKStealDepositPoint.h"
#include "Components/BoxComponent.h"
#include "Item/YKBaseItem.h"
#include "Core/Steal/YKStealGameMode.h"
#include "Core/YKTypes.h"


// Sets default values
AYKStealDepositPoint::AYKStealDepositPoint()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    PrimaryActorTick.bCanEverTick = false;

    // 네트워크 복제 설정
    bReplicates = true;

    // 반납 구역 충돌 컴포넌트 생성
    DepositCollision =
        CreateDefaultSubobject<UBoxComponent>(TEXT("DepositCollision"));

    RootComponent = DepositCollision;

    // 충돌 크기 설정
    DepositCollision->SetBoxExtent(FVector(150.0f, 150.0f, 100.0f));

    // 충돌 설정
    DepositCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    DepositCollision->SetCollisionObjectType(ECC_WorldDynamic);
    DepositCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    DepositCollision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);

    // Overlap 이벤트 활성화
    DepositCollision->SetGenerateOverlapEvents(true);

    // Overlap 이벤트 등록
    DepositCollision->OnComponentBeginOverlap.AddDynamic(
        this,
        &AYKStealDepositPoint::OnDepositOverlap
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

void AYKStealDepositPoint::OnDepositOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult
)
{
    // 1. 서버에서만 처리
    if (!HasAuthority())
    {
        return;
    }

    // 2. 반납 기능이 비활성화되어 있으면 무시
    if (!bCanDeposit)
    {
        return;
    }

    // 3. 유효하지 않은 Actor 무시
    if (!IsValid(OtherActor))
    {
        return;
    }

    // 4. 반납 구역의 팀 ID 확인
    if (DepositTeamID < 0 || DepositTeamID > 1)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Invalid Deposit Team ID: %d"),
            DepositTeamID
        );

        return;
    }

    // 5. 진입한 Actor가 아이템인지 확인
    AYKBaseItem* Item = Cast<AYKBaseItem>(OtherActor);

    if (!IsValid(Item))
    {
        return;
    }

    // 6. 운반 중인 아이템인지 확인
    if (Item->ItemState != EYKItemState::Carried)
    {
        return;
    }

    // 7. 아이템 점수 확인
    if (Item->ItemValue <= 0)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Invalid Item Value: %d"),
            Item->ItemValue
        );

        return;
    }

    // 8. GameMode 가져오기
    AYKStealGameMode* StealGameMode =
        Cast<AYKStealGameMode>(GetWorld()->GetAuthGameMode());

    if (!IsValid(StealGameMode))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("StealGameMode is missing.")
        );

        return;
    }

    // 9. 아이템 반납 처리
    const bool bDepositSuccess =
        Item->DepositItem(DepositTeamID);

    if (!bDepositSuccess)
    {
        return;
    }

    // 10. 반납 구역의 팀에 점수 지급
    const EYKTeam DepositTeam =
        static_cast<EYKTeam>(DepositTeamID);

    StealGameMode->AddTeamScore(
        DepositTeam,
        Item->ItemValue
    );

    // 11. 변경된 점수를 GameState에 공개
    StealGameMode->PublishScores();

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Item Deposited! Team: %d, Item: %s, Score: %d"),
        DepositTeamID,
        *Item->GetName(),
        Item->ItemValue
    );
}