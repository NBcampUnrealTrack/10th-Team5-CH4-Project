#include "Core/YKGameUserSettings.h"

UYKGameUserSettings* UYKGameUserSettings::GetYKGameUserSettings()
{
	//ini에 클래스 지정이 빠졌으면 엔진 기본 클래스라 nullptr
	return Cast<UYKGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UYKGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	bAlwaysOnVoice = false;
}
