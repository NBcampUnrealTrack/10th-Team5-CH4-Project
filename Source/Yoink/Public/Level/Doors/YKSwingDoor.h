#pragma once

#include "Level/Windows/YKFoldingWindow.h"
#include "YKSwingDoor.generated.h"

class UAudioComponent;
class USoundBase;

// The shared opening actor supplies the input relay, authority, and replicated pose.
// Local +X points out of the building; the origin is the center of the doorway.
UCLASS(Blueprintable)
class YOINK_API AYKSwingDoor : public AYKFoldingWindow
{
	GENERATED_BODY()

public:
	AYKSwingDoor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door") bool bDoubleLeaf = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door", meta=(EditCondition="!bDoubleLeaf")) bool bHingeOnPositiveY = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door") TObjectPtr<UMaterialInterface> PanelMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door") TObjectPtr<UMaterialInterface> InsetMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door|Police", meta=(ClampMin="100",Units="cm")) float PoliceApproachDistance = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door|Police", meta=(ClampMin="0.1",Units="s")) float PoliceCloseDelay = 1.25f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Door|Audio") TObjectPtr<UAudioComponent> DoorAudio;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Door|Audio") TObjectPtr<USoundBase> OpenSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Door|Audio") TObjectPtr<USoundBase> CloseSound;

	virtual float GetClearOpeningHeight() const override;
	virtual void SetLocalFocusHighlight(bool bFocused) override;
	virtual bool CanInteract(APawn* Interactor) const override;
	virtual bool RequestToggle(APawn* Interactor) override;

	//경찰 이동 경로가 문을 지날 때 경찰 쪽에서 부름. 경찰이 연 문은 경찰이 떠나면 저절로 닫힘
	bool OpenForPolice();

private:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> DoorPivots;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DoorParts;
	FTimerHandle PoliceApproachTimer;
	bool bOpenedForPolice = false;
	double PoliceClearSince = -1.0;
	double PendingCloseUntil = -1.0;

	virtual void ConfigureGeometry() override;
	virtual void ApplyOpeningPose(float Alpha) override;
	float HingeSide(int32 LeafIndex) const;
	void CheckPoliceApproach();
	void UpdateDoorAccess();
	bool IsPoliceInApproach() const;
	UFUNCTION() void HandleDoorStateChanged(bool bOpen);
};
