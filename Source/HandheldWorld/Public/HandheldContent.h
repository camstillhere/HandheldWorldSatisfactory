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

/** Registers the recipe and schematic and adds the research to the FICSMAS tree in the MAM. */
namespace HandheldContent
{
	void RegisterForWorld(UWorld* World);
	void GrantSchematic(UWorld* World);
}
