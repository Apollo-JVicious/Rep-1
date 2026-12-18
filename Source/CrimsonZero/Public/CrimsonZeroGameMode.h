#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CrimsonZeroGameMode.generated.h"

/**
 * ACrimsonZeroGameMode
 *
 * Configures ACrimsonZeroCharacter and ACrimsonZeroPlayerController as the
 * default playable classes, and suppresses pawn spawning on L_TitleScreen so
 * the 3D diorama camera remains unobstructed.
 */
UCLASS()
class CRIMSONZERO_API ACrimsonZeroGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACrimsonZeroGameMode();

	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
};
