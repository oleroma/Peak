#pragma once
#include "PeakCity.h"
#include "Core/Encounters.h"

class APeakCharacter;
class APeakSound
{
public:
	void Shout(const FVector&, float) { ++Shouts; }
	int32 Shouts = 0;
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
