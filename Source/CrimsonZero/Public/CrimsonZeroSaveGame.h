#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CrimsonZeroSaveGame.generated.h"

/**
 * UCrimsonZeroSaveGame
 *
 * Persistent player progression, best trial ranks/scores, discovered lore IDs,
 * and audio/graphics settings saved to slot "CrimsonZeroSlot" (index 0).
 */
UCLASS()
class CRIMSONZERO_API UCrimsonZeroSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DefaultSlotName = TEXT("CrimsonZeroSlot");
	static constexpr int32 DefaultUserIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	int32 AcademyShardsCollected = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	int32 ForestShardsCollected = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	FString BestAcademyRank = TEXT("D");

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	int32 BestAcademyScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	FString BestForestRank = TEXT("D");

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	int32 BestForestScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	TArray<FName> DiscoveredLoreIds;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	float MasterVolume = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	float MusicVolume = 0.85f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	float SfxVolume = 0.90f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	bool bMuted = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "CrimsonZero|SaveGame")
	int32 GraphicsQualityLevel = 2;
};
