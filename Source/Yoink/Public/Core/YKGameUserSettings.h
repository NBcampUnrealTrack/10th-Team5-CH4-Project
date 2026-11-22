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

	//누리 서버: 슬라이더 값 0~1 그대로 저장. 0.5(가운데)가 원래 상태 1배
	float GetMasterVolumeSlider() const { return MasterVolumeSlider; }
	float GetSFXVolumeSlider() const { return SFXVolumeSlider; }
	float GetMusicVolumeSlider() const { return MusicVolumeSlider; }
	float GetMouseSensitivitySlider() const { return MouseSensitivitySlider; }
	float GetVoiceVolumeSlider() const { return VoiceVolumeSlider; }
	void ChangeVoiceVolumeSlider(float NewValue) { VoiceVolumeSlider = FMath::Clamp(NewValue, 0.0f, 1.0f); }
	void ChangeMasterVolumeSlider(float NewValue) { MasterVolumeSlider = FMath::Clamp(NewValue, 0.0f, 1.0f); }
	void ChangeSFXVolumeSlider(float NewValue) { SFXVolumeSlider = FMath::Clamp(NewValue, 0.0f, 1.0f); }
	void ChangeMusicVolumeSlider(float NewValue) { MusicVolumeSlider = FMath::Clamp(NewValue, 0.0f, 1.0f); }
	void ChangeMouseSensitivitySlider(float NewValue) { MouseSensitivitySlider = FMath::Clamp(NewValue, 0.0f, 1.0f); }

	//감도 배수: 0 → 0.5배, 0.5 → 1배, 1 → 2배 (2의 거듭제곱이라 좌우 변화가 같은 느낌)
	float GetMouseSensitivityScale() const { return FMath::Pow(2.0f, (MouseSensitivitySlider - 0.5f) * 2.0f); }

	//지금 값으로 볼륨을 소리에 반영. 이 월드의 오디오 장치가 기본 베이스 믹스(SMIX_UserVolume)에 기억해서 맵을 옮겨도 유지됨
	void ApplyVolumes(const UObject* WorldContextObject) const;

private:
	//false면 누르고 말하기, true면 항상 켜기
	UPROPERTY(Config)
	bool bAlwaysOnVoice = false;

	UPROPERTY(Config)
	float MasterVolumeSlider = 0.5f;

	UPROPERTY(Config)
	float SFXVolumeSlider = 0.5f;

	UPROPERTY(Config)
	float MusicVolumeSlider = 0.5f;

	UPROPERTY(Config)
	float MouseSensitivitySlider = 0.5f;

	//상대 목소리 크기. Project Settings > Audio > VOIP Sound Class(SCL_Voice)에 적용됨
	UPROPERTY(Config)
	float VoiceVolumeSlider = 0.5f;
};
