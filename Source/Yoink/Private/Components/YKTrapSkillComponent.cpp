#include "Components/YKTrapSkillComponent.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/YKStatusEffectComponent.h"
#include "Core/YKPlayerState.h"
#include "Core/Steal/YKStealGameState.h"
#include "Item/Steal/YKMimicItem.h"
#include "Item/UseAble/YKBearTrap.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UYKTrapSkillComponent::UYKTrapSkillComponent()
{
    SetIsReplicatedByDefault(true);
    Slots = {TEXT("Mimic"), TEXT("BearTrap"), TEXT("StickyTrap")};
    static ConstructorHelpers::FObjectFinderOptional<UDataTable> Asset(TEXT("/Game/AYoink/Core/Data/DT_TrapSkills"));
    Table = Asset.Get();
}

const FYKTrapSkillRow* UYKTrapSkillComponent::GetRow(int32 Index) const
{
    return Table && Slots.IsValidIndex(Index) ? Table->FindRow<FYKTrapSkillRow>(Slots[Index], TEXT("TrapWheel")) : nullptr;
}

void UYKTrapSkillComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!GetOwner()->HasAuthority()) return;
    States.SetNum(Slots.Num());
    for (int32 i = 0; i < Slots.Num(); ++i)
    {
        const auto* Row = GetRow(i);
        if (Row && Row->RechargeSeconds > 0) States[i].Charges = FMath::Max(0, Row->MaxCharges);
    }
}

bool UYKTrapSkillComponent::IsInOwnHideout() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const AYKPlayerState* PS = Pawn ? Pawn->GetPlayerState<AYKPlayerState>() : nullptr;
    if (!PS || PS->GetTeamId() == EYKTeam::None) return false;
    for (TActorIterator<AYKStealDepositPoint> It(GetWorld()); It; ++It)
    {
        const auto* Box = Cast<UBoxComponent>(It->GetRootComponent());
        if (!Box || It->GetDepositTeamID() != static_cast<int32>(PS->GetTeamId())) continue;
        const FVector Local = Box->GetComponentTransform().InverseTransformPosition(Pawn->GetActorLocation()).GetAbs();
        const FVector Extent = Box->GetUnscaledBoxExtent();
        if (Local.X <= Extent.X && Local.Y <= Extent.Y && Local.Z <= Extent.Z) return true;
    }
    return false;
}

void UYKTrapSkillComponent::ServerUseTrapSkill_Implementation(int32 SlotIndex)
{
    auto* Player = Cast<AYKPlayerCharacter>(GetOwner());
    const auto* GS = GetWorld()->GetGameState();
    const auto* Match = Cast<AYKStealGameState>(GS);
    if (!Player || !GS || (Match && Match->IsGameplayInputLocked()) || !States.IsValidIndex(SlotIndex)) return;
    const auto* Row = GetRow(SlotIndex);
    auto& State = States[SlotIndex];
    if (!Row || State.Charges <= 0 || Row->RechargeSeconds <= 0) return;
    if (!Player->GetController() || Player->StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None) return;
    FString Failure;
    UClass* Class = Row->PlaceClass.LoadSynchronous();
    //칸에 지정된 클래스 종류에 맞는 설치 함수를 부름. 설치 제한(아지트 안, 개수)은 각 함수가 검사함
    bool bPlaced = false;
    if (Class && Class->IsChildOf(AYKBearTrap::StaticClass()))
    {
        bPlaced = AYKBearTrap::TryPlace(Class, Player, Failure) != nullptr;
    }
    else if (Class && Class->IsChildOf(AYKMimicItem::StaticClass()))
    {
        bPlaced = AYKMimicItem::TryPlace(Class, Player, Failure) != nullptr;
    }
    if (!bPlaced)
    {
        Player->ClientShowInteractLog(Failure.IsEmpty() ? FString(TEXT("Trap placement failed")) : Failure, FColor::Yellow);
        return;
    }
    if (State.Charges == Row->MaxCharges)
        State.NextChargeServerTime = GS->GetServerWorldTimeSeconds() + Row->RechargeSeconds;
    --State.Charges;
    UpdateRecharge();
}

void UYKTrapSkillComponent::UpdateRecharge()
{
    const double Now = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    double Earliest = TNumericLimits<double>::Max();
    for (int32 i = 0; i < States.Num(); ++i)
    {
        auto& State = States[i];
        const auto* Row = GetRow(i);
        if (!Row || State.NextChargeServerTime <= 0) continue;
        while (State.NextChargeServerTime <= Now && State.Charges < Row->MaxCharges)
        {
            ++State.Charges;
            State.NextChargeServerTime += Row->RechargeSeconds;
        }
        if (State.Charges == Row->MaxCharges) State.NextChargeServerTime = 0;
        else Earliest = FMath::Min(Earliest, State.NextChargeServerTime);
    }
    GetOwner()->ForceNetUpdate();
    if (Earliest != TNumericLimits<double>::Max())
        GetWorld()->GetTimerManager().SetTimer(RechargeTimer, this, &ThisClass::UpdateRecharge, FMath::Max(0.001, Earliest - Now), false);
}

void UYKTrapSkillComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorld()->GetTimerManager().ClearTimer(RechargeTimer);
    Super::EndPlay(Reason);
}

void UYKTrapSkillComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UYKTrapSkillComponent, States, COND_OwnerOnly);
}
