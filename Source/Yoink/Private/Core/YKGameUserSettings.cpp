#include "Core/YKGameUserSettings.h"

#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

//누리 서버: Content/AYoink/Audio/Mix 에셋. 패키징에 빠지지 않게 DefaultGame.ini DirectoriesToAlwaysCook에 폴더를 넣어 둠
static const TCHAR* YKMasterSoundClassPath = TEXT("/Game/AYoink/Audio/Mix/SCL_Master.SCL_Master");
static const TCHAR* YKSFXSoundClassPath = TEXT("/Game/AYoink/Audio/Mix/SCL_SFX.SCL_SFX");
static const TCHAR* YKMusicSoundClassPath = TEXT("/Game/AYoink/Audio/Mix/SCL_Music.SCL_Music");
static const TCHAR* YKVoiceSoundClassPath = TEXT("/Game/AYoink/Audio/Mix/SCL_Voice.SCL_Voice");

UYKGameUserSettings* UYKGameUserSettings::GetYKGameUserSettings()
{
	//ini에 클래스 지정이 빠졌으면 엔진 기본 클래스라 nullptr
	return Cast<UYKGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UYKGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	bAlwaysOnVoice = false;
	MasterVolumeSlider = 0.5f;
	SFXVolumeSlider = 0.5f;
	MusicVolumeSlider = 0.5f;
	MouseSensitivitySlider = 0.5f;
	VoiceVolumeSlider = 0.5f;
}

void UYKGameUserSettings::ApplyVolumes(const UObject* WorldContextObject) const
{
	//볼륨 배수: 0 → 소리 없음, 0.5 → 1배(원래), 1 → 2배
	USoundMix* UserVolumeMix = LoadObject<USoundMix>(nullptr, *GetDefault<UAudioSettings>()->DefaultBaseSoundMix.ToString());
	USoundClass* MasterClass = LoadObject<USoundClass>(nullptr, YKMasterSoundClassPath);
	USoundClass* SFXClass = LoadObject<USoundClass>(nullptr, YKSFXSoundClassPath);
	USoundClass* MusicClass = LoadObject<USoundClass>(nullptr, YKMusicSoundClassPath);
	if (!UserVolumeMix || !MasterClass || !SFXClass || !MusicClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Settings] 볼륨 에셋 없음: Mix %d, Master %d, SFX %d, Music %d (Project Settings > Audio > Default Base Sound Mix 확인)"),
			UserVolumeMix != nullptr, MasterClass != nullptr, SFXClass != nullptr, MusicClass != nullptr);
		return;
	}

	//페이드 0초로 바로 반영. Master는 자식(SFX, Music)에도 곱해짐 (bApplyToChildren)
	UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, UserVolumeMix, MasterClass, MasterVolumeSlider * 2.0f, 1.0f, 0.0f, true);
	UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, UserVolumeMix, SFXClass, SFXVolumeSlider * 2.0f, 1.0f, 0.0f, true);
	UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, UserVolumeMix, MusicClass, MusicVolumeSlider * 2.0f, 1.0f, 0.0f, true);

	//보이스는 SCL_Voice가 있을 때만 (없으면 나머지 볼륨은 그대로 동작)
	if (USoundClass* VoiceClass = LoadObject<USoundClass>(nullptr, YKVoiceSoundClassPath))
	{
		UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, UserVolumeMix, VoiceClass, VoiceVolumeSlider * 2.0f, 1.0f, 0.0f, true);
	}
	UE_LOG(LogTemp, Log, TEXT("[Settings] 볼륨 적용: 전체 %.2f, 효과음 %.2f, 배경음악 %.2f, 보이스 %.2f배"), MasterVolumeSlider * 2.0f, SFXVolumeSlider * 2.0f, MusicVolumeSlider * 2.0f, VoiceVolumeSlider * 2.0f);
}
