#pragma once
#include "PeakCity.h"
#include "Core/Encounters.h"
#include "Core/Synth.h"

class APeakCharacter;
class APeakSound
{
public:
	void Speak(PeakCore::Bark What, const FVector&, float, uint32) { ++Said[static_cast<int32>(What)]; }
	int32 Said[static_cast<int32>(PeakCore::Bark::Count)] = {};
};
class APeakGameMode : public AActor
{
public:
	static inline APeakGameMode* Only = nullptr;
	static APeakGameMode* Get(const UObject*) { return Only; }
	APeakCity* City() const { return TheCity; }
	APeakSound* Sound() const { return &const_cast<APeakGameMode*>(this)->TheSound; }
	const TArray<TObjectPtr<APeakCharacter>>& Characters() const { return Everyone; }
	const PeakCore::CrewPost* PostOf(APeakCharacter* Body) const { return Posts.Find(Body); }

	APeakCity* TheCity = nullptr;
	APeakSound TheSound;
	TArray<TObjectPtr<APeakCharacter>> Everyone;
	TMap<APeakCharacter*, PeakCore::CrewPost> Posts;
};
