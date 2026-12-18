#include "CrimsonZeroGameMode.h"

#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroPlayerController.h"
#include "Kismet/GameplayStatics.h"

ACrimsonZeroGameMode::ACrimsonZeroGameMode()
{
	DefaultPawnClass = ACrimsonZeroCharacter::StaticClass();
	PlayerControllerClass = ACrimsonZeroPlayerController::StaticClass();
}

UClass* ACrimsonZeroGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	if (CurrentMap.Contains(TEXT("TitleScreen"), ESearchCase::IgnoreCase))
	{
		return nullptr;
	}

	return Super::GetDefaultPawnClassForController_Implementation(InController);
}
