#include "ApexEngineAudio.h"

UApexEngineAudio::UApexEngineAudio(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	NumChannels = 1;
	bAllowSpatialization = true;
	bOverrideAttenuation = true;
	AttenuationOverrides.bAttenuate = true;
	AttenuationOverrides.bSpatialize = true;
	AttenuationOverrides.AttenuationShapeExtents = FVector(900.0);
	AttenuationOverrides.FalloffDistance = 14000.f;
}

bool UApexEngineAudio::Init(int32& SampleRate)
{
	NumChannels = 1;
	Synth.setRate(SampleRate);
	return true;
}

void UApexEngineAudio::SetTargets(const apex::SynthTargets& T)
{
	Rpm = T.rpm; Load = T.load; Squeal = T.squeal; Speed = T.speed; Rumble = T.rumble; Volume = T.gain; Siren = T.siren; Engine = T.engine;
}

int32 UApexEngineAudio::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	apex::SynthTargets T;
	T.rpm = Rpm; T.load = Load; T.squeal = Squeal; T.speed = Speed; T.rumble = Rumble; T.gain = Volume; T.siren = Siren; T.engine = Engine;
	Synth.render(OutAudio, NumSamples, 1, T);
	return NumSamples;
}
