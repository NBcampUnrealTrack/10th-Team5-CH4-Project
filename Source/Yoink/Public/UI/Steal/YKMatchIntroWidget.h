#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKMatchIntroWidget.generated.h"

class UImage;
class UMaterialInterface;
class UMediaPlayer;
class UMediaSoundComponent;
class UMediaSource;
class UMediaTexture;
class UTextBlock;

UCLASS()
class YOINK_API UYKMatchIntroWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Match Intro")
    void StartPlayback();

    UFUNCTION(BlueprintCallable, Category = "Match Intro")
    void StopPlayback();

protected:
    virtual void NativeDestruct() override;

    UPROPERTY(EditDefaultsOnly, Category = "Match Intro")
    TObjectPtr<UMediaSource> IntroSource;

    UPROPERTY(EditDefaultsOnly, Category = "Match Intro")
    TObjectPtr<UMaterialInterface> VideoMaterial;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> VideoImage;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> WaitingText;

private:
    UFUNCTION()
    void HandleMediaOpened(FString OpenedUrl);

    UFUNCTION()
    void HandleMediaOpenFailed(FString FailedUrl);

    UFUNCTION()
    void ShowWaitingForMatch();

    void HandleOpenTimeout();

    // 로컬 플레이어마다 별도의 재생기와 텍스처를 사용한다.
    UPROPERTY(Transient)
    TObjectPtr<UMediaPlayer> IntroPlayer;

    UPROPERTY(Transient)
    TObjectPtr<UMediaTexture> IntroTexture;

    UPROPERTY(Transient)
    TObjectPtr<UMediaSoundComponent> IntroSound;

    FTimerHandle MediaOpenTimer;
};
