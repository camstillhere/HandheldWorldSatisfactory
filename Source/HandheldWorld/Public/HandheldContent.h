#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "HandheldContent.generated.h"

/** Crafts the snow globe at the Equipment Workshop from FICSMAS parts. */
UCLASS(NotBlueprintable)
class UHandheldRecipe : public UFGRecipe
{
	GENERATED_BODY()

public:
	UHandheldRecipe();
};

/** MAM research that unlocks the snow globe recipe. */
UCLASS(NotBlueprintable)
class UHandheldSchematic : public UFGSchematic
{
	GENERATED_BODY()

public:
	UHandheldSchematic();
};

/** Registers the recipe and schematic, and unlocks them once the FICSMAS star has been researched. */
namespace HandheldContent
{
	void RegisterForWorld(UWorld* World);
	void GrantSchematic(UWorld* World);
	/** Call now and then: grants the recipe when the final FICSMAS research is done. */
	void UpdateUnlock(UWorld* World);
	TSubclassOf<class UFGItemDescriptor> GetItemClass();
}
