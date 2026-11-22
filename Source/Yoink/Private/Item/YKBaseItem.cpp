// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKBaseItem.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/DataTable.h"
#include "Core/YKDataTables.h"
#include "GameFramework/Pawn.h"
#include "Components/PrimitiveComponent.h"
#include "Blueprint/UserWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/PlayerState.h"
#include "Characters/YKPlayerController.h"

// Sets default values
AYKBaseItem::AYKBaseItem()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	// 아이템 메시 생성
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetCanEverAffectNavigation(false);

	// 루트 컴포넌트 설정
	RootComponent = ItemMesh;

	// 충돌 컴포넌트 생성
	InteractionCollision = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionCollision"));
	InteractionCollision->SetCanEverAffectNavigation(false);

	// 메시를 기준으로 충돌 영역 부착
	InteractionCollision->SetupAttachment(RootComponent);

	// 충돌 반경 설정
	InteractionCollision->SetSphereRadius(150.0f);

	// 충돌 설정
	InteractionCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionCollision->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionCollision->SetCollisionResponseToChannel(
		ECC_WorldDynamic,
		ECR_Overlap
	);

	// 충돌 이벤트 활성화
	InteractionCollision->SetGenerateOverlapEvents(true);

	// 외곽선 초기 설정
	ItemMesh->SetRenderCustomDepth(false);
	ItemMesh->SetCustomDepthStencilValue(OutlineStencilValue);

	// 충돌 이벤트 등록
	InteractionCollision->OnComponentBeginOverlap.AddDynamic(
		this,
		&AYKBaseItem::OnInteractionBeginOverlap
	);

	InteractionCollision->OnComponentEndOverlap.AddDynamic(
		this,
		&AYKBaseItem::OnInteractionEndOverlap
	);

	PickupProgressWidget = CreateDefaultSubobject<UWidgetComponent>(
		TEXT("PickupProgressWidget")
	);

	PickupProgressWidget->SetupAttachment(RootComponent);
	PickupProgressWidget->SetWidgetSpace(EWidgetSpace::Screen);
	PickupProgressWidget->SetDrawSize(FVector2D(320.0f, 100.0f));
	PickupProgressWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	PickupProgressWidget->SetVisibility(false);
	PickupProgressWidget->SetTwoSided(true);


	static ConstructorHelpers::FClassFinder<UUserWidget> PickupWidgetClass(
		TEXT("/Game/AYoink/UI/HJ/WBP_PickupProgress.WBP_PickupProgress_C")
	);

	if (PickupWidgetClass.Succeeded())
	{
		PickupProgressWidget->SetWidgetClass(PickupWidgetClass.Class);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("WBP_PickupProgress를 찾을 수 없습니다."));
	}
}

void AYKBaseItem::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();

    //기존 BP에 저장된 값도 적용해 아이템 때문에 NavMesh가 끊기지 않게 함
    TInlineComponentArray<UPrimitiveComponent*> Components;
    GetComponents(Components);
    for (UPrimitiveComponent* Component : Components)
    {
        Component->SetCanEverAffectNavigation(false);
    }
}

bool AYKBaseItem::CanBePickedUp() const
{
	return ItemState == EYKItemState::World ||
		ItemState == EYKItemState::Dropped ||
		ItemState == EYKItemState::Deposited;
}

bool AYKBaseItem::PickupItem()
{
	if (!HasAuthority())
		return false;

	if (!CanBePickedUp())
		return false;
	
	ItemState = EYKItemState::Carried;

	ForceNetUpdate();

	return true;
}

bool AYKBaseItem::DropItem()
{
	if (!HasAuthority())
		return false;

	if (ItemState != EYKItemState::Carried)
		return false;

	ItemState = EYKItemState::Dropped;
	DepositedTeamID = INDEX_NONE;

	ForceNetUpdate();

	return true;
}

//플레이어가 호출하면 아이템이 기지boxactor에 반납됨
bool AYKBaseItem::DepositItem(int32 TeamID)
{
	if (!HasAuthority())
		return false;

	// 운반 중이거나 내려놓은 아이템만 허용
	if (ItemState != EYKItemState::Carried &&
		ItemState != EYKItemState::Dropped)
	{
		return false;
	}

	if (TeamID == INDEX_NONE)
		return false;

	ItemState = EYKItemState::Deposited;
	DepositedTeamID = TeamID;

	ForceNetUpdate();

	return true;
}

int32 AYKBaseItem::GetCurrentItemValue() const
{
	return ItemValue;
}

float AYKBaseItem::GetPickupSeconds() const
{
	return ItemTime;
}

void AYKBaseItem::InitializeItemData()
{
	if (!ItemDataTable)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ItemDataTable is not assigned: %s"),
			*GetName());

		return;
	}

	if (ItemID.IsNone())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ItemID is None: %s"),
			*GetName());

		return;
	}

	const FYKItemData* Data =
		ItemDataTable->FindRow<FYKItemData>(
			ItemID,
			TEXT("InitializeItemData")
		);

	if (!Data)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Item Data not found: %s"),
			*ItemID.ToString());

		return;
	}

	ItemName = Data->ItemName;
	ItemValue = Data->ItemValue;
	ItemWeight = Data->ItemWeight;
	ItemTime = Data->ItemGetTime;

	UE_LOG(LogTemp, Log,
		TEXT("Item Data Loaded: %s / Value: %d / Weight: %d"),
		*ItemName.ToString(),
		ItemValue,
		ItemWeight);
}

// Called when the game starts or when spawned
void AYKBaseItem::BeginPlay()
{
	Super::BeginPlay();
	
	InitializeItemData();
}

void AYKBaseItem::OnRep_ItemState()
{
}

// Called every frame
void AYKBaseItem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void AYKBaseItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AYKBaseItem, ItemState);
	DOREPLIFETIME(AYKBaseItem, DepositedTeamID);
}

bool AYKBaseItem::UseItem(AYKPlayerCharacter* Player)
{
	return false;
}

void AYKBaseItem::SetOutlineEnabled(bool bEnabled)
{
	if (!IsValid(ItemMesh))
		return;

	ItemMesh->SetRenderCustomDepth(bEnabled);
}

void AYKBaseItem::OnInteractionBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult
)
{
	APawn* OverlappingPawn = Cast<APawn>(OtherActor);

	if (!IsValid(OverlappingPawn))
		return;

	// 로컬 플레이어만 처리
	if (!OverlappingPawn->IsLocallyControlled())
		return;

	// 획득 가능한 아이템만 외곽선 표시
	if (!CanBePickedUp())
		return;

	// 기존 외곽선 표시
	SetOutlineEnabled(true);

	// E 키 안내 표시
	if (AYKPlayerController* PC =
		Cast<AYKPlayerController>(OverlappingPawn->GetController()))
	{
		PC->SetPickupPromptVisible(true);
	}
}

void AYKBaseItem::OnInteractionEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex
)
{
	APawn* OverlappingPawn = Cast<APawn>(OtherActor);

	if (!IsValid(OverlappingPawn))
		return;

	if (!OverlappingPawn->IsLocallyControlled())
		return;

	// 기존 외곽선 숨김
	SetOutlineEnabled(false);

	// E 키 안내 숨김
	if (AYKPlayerController* PC =
		Cast<AYKPlayerController>(OverlappingPawn->GetController()))
	{
		PC->SetPickupPromptVisible(false);
	}
}

void AYKBaseItem::SetLastCarrierPlayerState(APlayerState* Player)
{
	if (!HasAuthority())
	{
		return;
	}

	LastCarrierPlayerState = Player;
}

APlayerState* AYKBaseItem::GetLastCarrierPlayerState() const
{
	return LastCarrierPlayerState;
}