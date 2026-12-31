#include "HandheldContent.h"
#include "HandheldTool.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "FGResearchTree.h"
#include "FGResearchTreeNode.h"
#include "FGSchematicManager.h"
#include "FGResearchManager.h"
#include "FGCharacterPlayer.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Registry/ModContentRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogHandheldContent, Log, All);
#define HC_LOG(Fmt, ...) UE_LOG(LogHandheldContent, Display, TEXT("MINIWORLD| " Fmt), ##__VA_ARGS__)

namespace
{
	const FName ModReference(TEXT("HandheldWorld"));

	TSubclassOf<UFGItemDescriptor> FindItem(const TCHAR* Path)
	{
		return LoadClass<UFGItemDescriptor>(nullptr, Path);
	}
}

UHandheldRecipe::UHandheldRecipe()
{
	mDisplayName = FText::FromString(TEXT("FICSMAS Snow Globe"));
	mDisplayNameOverride = true;
	mManufactoringDuration = 15.f;
	mManualManufacturingMultiplier = 1.f;
	mProduct.Add(FItemAmount(HandheldContent::GetItemClass(), 1));
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C"))));

	const TCHAR* Parts[] = {
		TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_Snow.Desc_Snow_C"),
		TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasBallCluster.Desc_XmasBallCluster_C"),
		TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasWreath.Desc_XmasWreath_C"),
		TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasStar.Desc_XmasStar_C"),
		TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasBow.Desc_XmasBow_C"),
	};
	for (const TCHAR* Path : Parts)
	{
		mIngredients.Add(FItemAmount(FindItem(Path), 1));
	}
}

void UHandheldRecipe::RefreshProduct()
{
	if (mProduct.Num() > 0)
	{
		mProduct[0].ItemClass = HandheldContent::GetItemClass();
	}
}

UHandheldSchematic::UHandheldSchematic()
{
	mType = ESchematicType::EST_Custom;
	mDisplayName = FText::FromString(TEXT("FICSMAS Snow Globe"));
	mDescription = FText::FromString(TEXT("A keepsake snow globe holding a live view of your factory. Unlocked by the FICSMAS star. Craft it at the Equipment Workshop."));
	mTechTier = 0;
	static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/HandheldWorld/Item/IconDesc_HandheldWorld_256.IconDesc_HandheldWorld_256"));
	if (Icon.Succeeded())
	{
		mSchematicIcon.SetResourceObject(Icon.Object);
		mSchematicIcon.SetImageSize(FVector2D(256.f, 256.f));
		mSmallSchematicIcon = Icon.Object;
	}
	mTimeToComplete = 30.f;
	mCost.Add(FItemAmount(FindItem(TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasBallCluster.Desc_XmasBallCluster_C")), 2));

	static ConstructorHelpers::FClassFinder<UFGUnlockRecipe> UnlockClass(TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe"));
	UFGUnlockRecipe* Unlock = UnlockClass.Succeeded()
		? Cast<UFGUnlockRecipe>(CreateDefaultSubobject(TEXT("UnlockSnowGlobeRecipe"), UFGUnlockRecipe::StaticClass(), UnlockClass.Class, true, false))
		: nullptr;
	if (!Unlock)
	{
		return;
	}
	if (FArrayProperty* Arr = FindFProperty<FArrayProperty>(UFGUnlockRecipe::StaticClass(), TEXT("mRecipes")))
	{
		FScriptArrayHelper Helper(Arr, Arr->ContainerPtrToValuePtr<void>(Unlock));
		Helper.EmptyValues();
		const int32 Idx = Helper.AddValue();
		if (FClassProperty* Inner = CastField<FClassProperty>(Arr->Inner))
		{
			Inner->SetObjectPropertyValue(Helper.GetRawPtr(Idx), UHandheldRecipe::StaticClass());
		}
	}
	mUnlocks.Add(Unlock);
}

void HandheldContent::RegisterForWorld(UWorld* World)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	UModContentRegistry* Registry = UModContentRegistry::Get(World);
	if (!Registry)
	{
		return;
	}
	GetMutableDefault<UHandheldRecipe>()->RefreshProduct();
	Registry->RegisterSchematic(ModReference, UHandheldSchematic::StaticClass());
	HC_LOG("registered schematic and recipe in %s", *World->GetName());
}

void HandheldContent::GrantSchematic(UWorld* World)
{
	AFGSchematicManager* Manager = World ? AFGSchematicManager::Get(World) : nullptr;
	AFGCharacterPlayer* Char = World ? Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (Manager && Char)
	{
		Manager->GiveAccessToSchematic(UHandheldSchematic::StaticClass(), Char);
		HC_LOG("schematic granted");
	}
	else
	{
		HC_LOG("grant failed: manager=%d player=%d", Manager != nullptr, Char != nullptr);
	}
}

void HandheldContent::UpdateUnlock(UWorld* World)
{
	AFGSchematicManager* Manager = World ? AFGSchematicManager::Get(World) : nullptr;
	AFGCharacterPlayer* Char = World ? Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	TSubclassOf<UFGSchematic> Star = LoadClass<UFGSchematic>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/XMas_RS/Research_XMas_5.Research_XMas_5_C"));
	if (Manager && Char && Star && Manager->IsSchematicPurchased(Star) && !Manager->IsSchematicPurchased(UHandheldSchematic::StaticClass()))
	{
		Manager->GiveAccessToSchematic(UHandheldSchematic::StaticClass(), Char);
		HC_LOG("FICSMAS star researched: snow globe recipe unlocked");
	}
}

TSubclassOf<UFGItemDescriptor> HandheldContent::GetItemClass()
{
	static TSubclassOf<UFGItemDescriptor> Cached;
	if (!Cached)
	{
		Cached = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/HandheldWorld/Item/Desc_HandheldWorld.Desc_HandheldWorld_C"));
	}
	return Cached ? Cached : TSubclassOf<UFGItemDescriptor>(UHandheldDescriptor::StaticClass());
}

void HandheldContent::EnsureBeltIndex()
{
	static TSubclassOf<UFGItemDescriptor> Gift;
	if (!Gift)
	{
		Gift = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_Gift.Desc_Gift_C"));
	}
	UFGItemDescriptor* Native = GetMutableDefault<UHandheldDescriptor>();
	const TSubclassOf<UFGItemDescriptor> Item = GetItemClass();
	UFGItemDescriptor* Blueprint = Item ? Item->GetDefaultObject<UFGItemDescriptor>() : Native;
	// The belt renderer only indexes items it knows; fall back to the gift so ours is never -1.
	int32 Index = Blueprint != Native ? Blueprint->mItemIndex : INDEX_NONE;
	if (Index == INDEX_NONE && Gift)
	{
		Index = Gift->GetDefaultObject<UFGItemDescriptor>()->mItemIndex;
	}
	if (Index == INDEX_NONE)
	{
		return;
	}
	for (UFGItemDescriptor* Desc : { Blueprint, Native })
	{
		if (Desc->mItemIndex == INDEX_NONE)
		{
			HC_LOG("belt index for %s set to %d", *Desc->GetClass()->GetName(), Index);
			Desc->mItemIndex = Index;
		}
	}
}
