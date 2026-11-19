// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKJoinRoomLoadingWidget.generated.h"

class UTextBlock;
class UImage;
class UButton;
class UYKSessionSubsystem;
class UFindRoomWidget;

UCLASS()
class YOINK_API UYKJoinRoomLoadingWidget : public UUserWidget
{
	GENERATED_BODY()
	

public:

    // 입장할 방 이름 설정
    void SetRoomName(const FString& RoomName);

    // 부모 방 찾기 위젯 설정
    void SetParentFindRoomWidget(UFindRoomWidget* InParentWidget);

protected:

    virtual void NativeConstruct() override;

    virtual void NativeTick(
        const FGeometry& MyGeometry,
        float InDeltaTime
    ) override;

    // 방 이름
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RoomNameText;

    // 회전 로딩 이미지
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> LoadingSpinner;

    // 취소 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CancelButton;

    // 세션 시스템
    UPROPERTY()
    TObjectPtr<UYKSessionSubsystem> SessionSubsystem;

    // 공전 각도
    float OrbitAngle = 0.0f;

    // 공전 반지름
    float OrbitRadius = 20.0f;

    // 공전 속도
    float OrbitSpeed = 3.0f;

    // 취소 버튼 이벤트
    UFUNCTION()
    void OnCancelClicked();

    // 부모 방 찾기 위젯
    UPROPERTY()
    TObjectPtr<UFindRoomWidget> ParentFindRoomWidget;


};
