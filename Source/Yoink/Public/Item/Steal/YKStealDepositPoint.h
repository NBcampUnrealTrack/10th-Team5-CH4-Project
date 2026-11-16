// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKStealDepositPoint.generated.h"

class UBoxComponent;
class AYKBaseItem;

UCLASS()
class YOINK_API AYKStealDepositPoint : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AYKStealDepositPoint();

    // 소속 팀 번호 반환
    UFUNCTION(BlueprintPure, Category = "Deposit")
    int32 GetDepositTeamID() const
    {
        return DepositTeamID;
    }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

    // DepositBox 충돌 영역
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Deposit")
    TObjectPtr<UBoxComponent> DepositCollision;

    // DepositBox 소속 팀
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deposit")
    int32 DepositTeamID = 0;

    // 점수 영역 활성화 여부
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deposit")
    bool bCanDeposit = true;

    // 플레이어가 반납 구역에 진입했을 때
  /*  UFUNCTION()
    void OnDepositOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );*/

    // 아이템이 DepositBox 영역에 들어왔을 때
    UFUNCTION()
    void OnItemBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    // 아이템이 DepositBox 영역에서 나갔을 때
    UFUNCTION()
    void OnItemEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex
    );


    // 현재 DepositBox 점수에 반영된 아이템 목록
    TSet<TWeakObjectPtr<AYKBaseItem>> ScoredItems;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

    // 아이템이 DepositPoint 영역 안에 있는지 확인하고 점수를 반영함
    void TryScoreItemIfOverlapping(AYKBaseItem* Item);

    //미믹이 우리 팀 아지트인지 확인할 때 읽음
    int32 GetDepositTeamID() const { return DepositTeamID; }

};
