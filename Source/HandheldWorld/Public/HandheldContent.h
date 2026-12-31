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
	/** Points the product at the Blueprint item once mod content is loadable. */
	void RefreshProduct();
};

/** Hidden schematic that unlocks the recipe for saves that already have the star. */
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
	/** Call now and then: grants the recipe to saves that had already researched the FICSMAS star. */
	void UpdateUnlock(UWorld* World);
	TSubclassOf<class UFGItemDescriptor> GetItemClass();
	/** Gives both item classes a valid conveyor index, so a globe on a belt cannot crash the game. */
	void EnsureBeltIndex();
}
