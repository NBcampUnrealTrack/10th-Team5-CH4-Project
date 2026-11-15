// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKStealDepositPoint.generated.h"

class UBoxComponent;

UCLASS()
class YOINK_API AYKStealDepositPoint : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AYKStealDepositPoint();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

    // 반납 구역 충돌 영역
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Deposit")
    TObjectPtr<UBoxComponent> DepositCollision;

    // 반납 구역의 소유 팀
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deposit")
    int32 DepositTeamID = 0;

    // 반납 기능 활성화 여부
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deposit")
    bool bCanDeposit = true;

    // 플레이어가 반납 구역에 진입했을 때
    UFUNCTION()
    void OnDepositOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
