#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "YKGameUserSettings.generated.h"

//엔진 설정(그래픽, 해상도, 창모드)에 보이스 방식을 더해 PC의 GameUserSettings.ini에 같이 저장함
//DefaultEngine.ini의 GameUserSettingsClassName으로 엔진이 이 클래스를 쓰게 함
UCLASS()
class YOINK_API UYKGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UYKGameUserSettings* GetYKGameUserSettings();

	//값만 바꿈. 저장은 ApplySettings(안에서 SaveSettings)가 함
	void ChangeAlwaysOnVoice(bool bNewAlwaysOnVoice) { bAlwaysOnVoice = bNewAlwaysOnVoice; }
	bool IsAlwaysOnVoice() const { return bAlwaysOnVoice; }

	virtual void SetToDefaults() override;

private:
	//false면 누르고 말하기, true면 항상 켜기
	UPROPERTY(Config)
	bool bAlwaysOnVoice = false;
};
