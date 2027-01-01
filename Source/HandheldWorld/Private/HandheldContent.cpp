#include "HandheldContent.h"
#include "HandheldTool.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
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
	const FName ModReference(TEXT("ficsmas_snow_globe_handheld_map"));

	TSubclassOf<UFGItemDescriptor> FindItem(const TCHAR* Path)
	{
		return LoadClass<UFGItemDescriptor>(nullptr, Path);
	}

	// Loads once and roots the class, so a cached pointer survives garbage collection between worlds.
	UClass* LoadKept(UClass*& Cache, const TCHAR* Path)
	{
		if (!Cache)
		{
			Cache = LoadClass<UFGItemDescriptor>(nullptr, Path);
			if (Cache)
			{
				Cache->AddToRoot();
			}
		}
		return Cache;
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
	static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/ficsmas_snow_globe_handheld_map/Item/IconDesc_HandheldWorld_256.IconDesc_HandheldWorld_256"));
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

namespace
{
	// Gives a schematic an unlock for the snow globe recipe, owned by the given object.
	UFGUnlockRecipe* MakeRecipeUnlock(UObject* Outer, UClass* UnlockClass)
	{
		UFGUnlockRecipe* Unlock = NewObject<UFGUnlockRecipe>(Outer, UnlockClass, TEXT("UnlockSnowGlobeReward"));
		FArrayProperty* Arr = FindFProperty<FArrayProperty>(UFGUnlockRecipe::StaticClass(), TEXT("mRecipes"));
		FClassProperty* Inner = Arr ? CastField<FClassProperty>(Arr->Inner) : nullptr;
		if (!Inner)
		{
			return nullptr;
		}
		FScriptArrayHelper Helper(Arr, Arr->ContainerPtrToValuePtr<void>(Unlock));
		Helper.EmptyValues();
		const int32 Idx = Helper.AddValue();
		Inner->SetObjectPropertyValue(Helper.GetRawPtr(Idx), UHandheldRecipe::StaticClass());
		return Unlock;
	}

	// Adds the globe to the rewards of the final FICSMAS research, beside the Wonder Star.
	void AddStarReward()
	{
		UClass* Star = LoadClass<UFGSchematic>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/XMas_RS/Research_XMas_5.Research_XMas_5_C"));
		UClass* UnlockClass = LoadClass<UFGUnlockRecipe>(nullptr, TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C"));
		FArrayProperty* Unlocks = FindFProperty<FArrayProperty>(UFGSchematic::StaticClass(), TEXT("mUnlocks"));
		FObjectProperty* Entry = Unlocks ? CastField<FObjectProperty>(Unlocks->Inner) : nullptr;
		if (!Star || !UnlockClass || !Entry)
		{
			HC_LOG("star reward: missing star=%d unlock=%d property=%d", Star != nullptr, UnlockClass != nullptr, Entry != nullptr);
			return;
		}
		UObject* Defaults = Star->GetDefaultObject();
		FScriptArrayHelper Helper(Unlocks, Unlocks->ContainerPtrToValuePtr<void>(Defaults));
		for (int32 i = 0; i < Helper.Num(); ++i)
		{
			const UObject* Existing = Entry->GetObjectPropertyValue(Helper.GetRawPtr(i));
			if (Existing && Existing->GetFName() == TEXT("UnlockSnowGlobeReward"))
			{
				return;
			}
		}
		if (UFGUnlockRecipe* Unlock = MakeRecipeUnlock(Defaults, UnlockClass))
		{
			const int32 Idx = Helper.AddValue();
			Entry->SetObjectPropertyValue(Helper.GetRawPtr(Idx), Unlock);
			HC_LOG("star reward: snow globe added to the FICSMAS star research");
		}
	}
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
	AddStarReward();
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
	AddStarReward();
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
	static UClass* Kept = nullptr;
	const TSubclassOf<UFGItemDescriptor> Cached = LoadKept(Kept, TEXT("/ficsmas_snow_globe_handheld_map/Item/Desc_HandheldWorld.Desc_HandheldWorld_C"));
	return Cached ? Cached : TSubclassOf<UFGItemDescriptor>(UHandheldDescriptor::StaticClass());
}

void HandheldContent::EnsureBeltIndex()
{
	static UClass* Kept = nullptr;
	const TSubclassOf<UFGItemDescriptor> Gift = LoadKept(Kept, TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_Gift.Desc_Gift_C"));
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
		// The native stand-in is ours alone, so keep it in step with each new world's numbering.
		if (Desc->mItemIndex == INDEX_NONE || (Desc == Native && Desc->mItemIndex != Index))
		{
			HC_LOG("belt index for %s set to %d", *Desc->GetClass()->GetName(), Index);
			Desc->mItemIndex = Index;
		}
	}
}
