// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKJoinRoomLoadingWidget.h"

#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Core/YKSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "UI/FindRoomWidget.h"

void UYKJoinRoomLoadingWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 세션 서브시스템 가져오기
    if (GetGameInstance())
    {
        SessionSubsystem =
            GetGameInstance()->GetSubsystem<UYKSessionSubsystem>();
    }

    // 취소 버튼 이벤트 연결
    if (CancelButton)
    {
        CancelButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKJoinRoomLoadingWidget::OnCancelClicked
        );
    }

    if (LoadingSpinner)
    {
        LoadingSpinner->SetRenderTransformPivot(
            FVector2D(0.5f, 0.5f)
        );

    }
}

void UYKJoinRoomLoadingWidget::NativeTick(
    const FGeometry& MyGeometry,
    float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!LoadingSpinner)
    {
        return;
    }

    // 각도 갱신
    OrbitAngle += InDeltaTime * OrbitSpeed;

    if (OrbitAngle >= 2.0f * PI)
    {
        OrbitAngle -= 2.0f * PI;
    }

    // 원형 궤도 좌표 계산
    const float X = FMath::Cos(OrbitAngle) * OrbitRadius;
    const float Y = FMath::Sin(OrbitAngle) * OrbitRadius;

    // 이미지 위치 이동
    LoadingSpinner->SetRenderTranslation(
        FVector2D(X, Y)
    );
}

void UYKJoinRoomLoadingWidget::SetRoomName(
    const FString& RoomName)
{
    if (RoomNameText)
    {
        RoomNameText->SetText(
            FText::FromString(RoomName)
        );
    }
}

void UYKJoinRoomLoadingWidget::OnCancelClicked()
{
    // 서버 접속 취소
    if (SessionSubsystem)
    {
        SessionSubsystem->CancelJoinRoom();
    }

    // 부모 화면에 취소 사실 전달
    if (ParentFindRoomWidget)
    {
        ParentFindRoomWidget->HandleJoinCancelled();
    }

    RemoveFromParent();
}

void UYKJoinRoomLoadingWidget::SetParentFindRoomWidget(
    UFindRoomWidget* InParentWidget)
{
    ParentFindRoomWidget = InParentWidget;
}