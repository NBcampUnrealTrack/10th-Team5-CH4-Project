#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseItem.h"
#include "YKMimicItem.generated.h"

class ACharacter;
class AYKMimicDancer;
class AYKStealDepositPoint;

//금괴인 척하는 미믹임. 플레이어가 자기 팀 아지트 안에서만 발밑에 놓고 팀당 1개만 있음
//상대 팀이 훔쳐서 그 아지트 박스를 벗어나면 들고 있던 사람을 스턴시키고 춤추는 미믹으로 바뀜
UCLASS(Abstract, Blueprintable)
class YOINK_API AYKMimicItem : public AYKBaseItem
{
	GENERATED_BODY()

public:
	AYKMimicItem();

	//서버에서 호출함. 놓은 사람이 자기 팀 아지트 안에 있고 그 팀 미믹이 없으면 발밑 바닥에 만듦. 못 놓은 이유는 OutFailReason에 담음
	static AYKMimicItem* TryPlace(TSubclassOf<AYKMimicItem> MimicClass, ACharacter* Placer, FString& OutFailReason);

	//놓은 팀은 들 수 없음. 우리 팀이 박스 밖으로 옮겨 두면 상대가 줍자마자 발동해서 막음
	bool CanBeCarriedBy(const ACharacter* Carrier) const;

	//가짜라서 아지트에 있어도 점수에 들어가지 않음
	virtual int32 GetCurrentItemValue() const override;

	//위치가 그 아지트 박스 안인지 확인함. 박스가 회전돼 있어도 박스 기준으로 봄. 곰덫도 씀
	static bool IsInsideDeposit(const AYKStealDepositPoint* DepositPoint, const FVector& Location);

	//캐릭터의 팀 번호임. 팀이 없으면 INDEX_NONE. 곰덫도 씀
	static int32 GetCharacterTeamId(const ACharacter* Character);

protected:
	virtual void BeginPlay() override;

	//서버에서만 돎. 상대 팀이 들고 아지트 박스를 벗어났는지 확인함
	virtual void Tick(float DeltaTime) override;

	//정체가 드러났을 때 들고 있던 사람 주위에서 춤출 액터임. BP에서 지정함
	UPROPERTY(EditDefaultsOnly, Category = "Mimic")
	TSubclassOf<AYKMimicDancer> DancerClass;

private:
	//들고 있던 사람에게서 떨어지고 스턴을 건 뒤 춤추는 미믹으로 바뀜
	void Reveal(ACharacter* Carrier);

	//놓은 사람의 팀임. 이 팀이 들면 발동하지 않음
	int32 OwnerTeamId = INDEX_NONE;

	//놓인 아지트임. 상대가 이 박스를 벗어나면 발동함
	TWeakObjectPtr<AYKStealDepositPoint> HomeDepositPoint;
};
