#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "ApexSynth.h"
#include <atomic>
#include "ApexEngineAudio.generated.h"

/** Procedural engine, tyre, wind and siren sound for one car. */
UCLASS()
class UApexEngineAudio : public USynthComponent
{
	GENERATED_BODY()

public:
	UApexEngineAudio(const FObjectInitializer& ObjectInitializer);

	/** Game thread: publish the latest values for the audio thread to glide toward. */
	void SetTargets(const apex::SynthTargets& T);

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	apex::CarSynth Synth;
	std::atomic<float> Rpm{1500.f}, Load{0.f}, Squeal{0.f}, Speed{0.f}, Rumble{0.f}, Volume{0.f}, Siren{0.f};
	std::atomic<int32> Engine{4};
};
