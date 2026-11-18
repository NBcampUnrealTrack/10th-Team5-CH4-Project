// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/YKDataTables.h"
#include "Components/WidgetComponent.h"
#include "YKBaseItem.generated.h"

class USphereComponent;
class UDataTable;
class AYKPlayerCharacter;
class UPrimitiveComponent;
class APlayerState;

UCLASS(BlueprintType, Blueprintable)
class YOINK_API AYKBaseItem : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AYKBaseItem();

    virtual void PostRegisterAllComponents() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
    TObjectPtr<UStaticMeshComponent> ItemMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
    TObjectPtr<USphereComponent> InteractionCollision;

    // 아이템 기본 정보
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
    FName ItemID = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
    FText ItemName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
    int32 ItemValue = 0;

    // 아이템 무게
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
    int32 ItemWeight = 0;

    // 아이템 줍는시간
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
    float ItemTime = 0.0f;

    // 아이템 현재 상태
    UPROPERTY(ReplicatedUsing = OnRep_ItemState, VisibleInstanceOnly, BlueprintReadOnly, Category = "Item")
    EYKItemState ItemState = EYKItemState::World;

    // 반납된 팀 ID
    UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Item")
    int32 DepositedTeamID = INDEX_NONE;

    // 아이템 획득 가능 여부
    UFUNCTION(BlueprintPure, Category = "Item")
    bool CanBePickedUp() const;

    // 아이템 상태 변경
    bool PickupItem();
    bool DropItem();
    bool DepositItem(int32 TeamID);


    // 현재 아이템 가치 반환
    UFUNCTION(BlueprintPure, Category = "Item")
    virtual int32 GetCurrentItemValue() const;

    // 현재 아이템 시간 반환
    UFUNCTION(BlueprintPure, Category = "Item")
    float GetPickupSeconds() const;

    // 아이템 외곽선 활성화/비활성화
    UFUNCTION(BlueprintCallable, Category = "Item|Outline")
    void SetOutlineEnabled(bool bEnabled);

    //아이템 획득 위젯추가
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item|UI")
    TObjectPtr<UWidgetComponent> PickupProgressWidget;


    // 마지막으로 아이템을 운반한 플레이어 기록
    void SetLastCarrierPlayerState(APlayerState* Player);

    // 마지막 운반자 반환
    APlayerState* GetLastCarrierPlayerState() const;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

    UFUNCTION()
    void OnRep_ItemState();

    // 아이템 정보를 읽어올 데이터테이블
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Data")
    TObjectPtr<UDataTable> ItemDataTable;

    // DataTable에서 아이템 정보 초기화
    virtual void InitializeItemData();

    // 아이템 줍기 범위 진입
    UFUNCTION()
    void OnInteractionBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    // 아이템 줍기 범위 이탈
    UFUNCTION()
    void OnInteractionEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex
    );

    //외곽선관련
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Outline")
    int32 OutlineStencilValue = 1;

    // 마지막 운반자. 서버의 개인 통계 계산에 사용
    UPROPERTY(Transient)
    TObjectPtr<APlayerState> LastCarrierPlayerState = nullptr;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;

    // 아이템 사용. 자식 클래스에서 효과를 재정의함
    virtual bool UseItem(AYKPlayerCharacter* Player);
};
