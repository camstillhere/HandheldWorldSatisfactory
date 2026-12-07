#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "HandheldTool.generated.h"

/** Hand-held FICSMAS snow globe (equipment item). Primary fire starts/stops the navigator. */
UCLASS(NotBlueprintable)
class AHandheldTool : public AFGEquipment
{
	GENERATED_BODY()

public:
	AHandheldTool();

	/** Number of primary-fire presses seen so far; the module compares it to its own copy. */
	static int32 UsePressCount;

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent ActionEvent) override;
};

/** Inventory item for the miniature. */
UCLASS(NotBlueprintable)
class UHandheldDescriptor : public UFGEquipmentDescriptor
{
	GENERATED_BODY()

public:
	UHandheldDescriptor();
};
