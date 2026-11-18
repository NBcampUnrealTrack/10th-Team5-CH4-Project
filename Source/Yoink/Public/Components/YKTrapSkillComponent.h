#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/YKDataTables.h"
#include "YKTrapSkillComponent.generated.h"

USTRUCT()
struct FYKTrapSkillState
{
    GENERATED_BODY()
    UPROPERTY()
    int32 Charges = 0;
    UPROPERTY()
    double NextChargeServerTime = 0;
};

UCLASS(ClassGroup=(Player), meta=(BlueprintSpawnableComponent))
class YOINK_API UYKTrapSkillComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UYKTrapSkillComponent();
    bool IsInOwnHideout() const;
    const FYKTrapSkillRow* GetRow(int32 Index) const;
    const TArray<FYKTrapSkillState>& GetStates() const { return States; }
    UFUNCTION(Server, Reliable)
    void ServerUseTrapSkill(int32 SlotIndex);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
    UPROPERTY(EditDefaultsOnly, Category="Trap")
    TObjectPtr<UDataTable> Table;
    UPROPERTY(EditDefaultsOnly, Category="Trap")
    TArray<FName> Slots;
    UPROPERTY(Replicated)
    TArray<FYKTrapSkillState> States;
    FTimerHandle RechargeTimer;
    void UpdateRecharge();
};
