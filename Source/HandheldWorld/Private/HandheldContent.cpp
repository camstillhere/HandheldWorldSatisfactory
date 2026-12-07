#include "HandheldContent.h"
#include "HandheldTool.h"
#include "Engine/World.h"
#include "FGResearchTree.h"
#include "FGResearchTreeNode.h"
#include "FGSchematicManager.h"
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
	bool bTreeEdited = false;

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
	mProduct.Add(FItemAmount(UHandheldDescriptor::StaticClass(), 1));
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

UHandheldSchematic::UHandheldSchematic()
{
	mType = ESchematicType::EST_MAM;
	mDisplayName = FText::FromString(TEXT("FICSMAS Snow Globe"));
	mDescription = FText::FromString(TEXT("A keepsake snow globe holding a live view of your factory. Craft it at the Equipment Workshop."));
	mTechTier = 0;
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
	// Replaces the value of the field whose name starts with Prefix inside an exported struct text.
	bool ReplaceField(FString& Text, const FString& Prefix, const FString& NewValue)
	{
		const int32 Start = Text.Find(Prefix, ESearchCase::CaseSensitive);
		if (Start == INDEX_NONE)
		{
			return false;
		}
		const int32 Eq = Text.Find(TEXT("="), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
		if (Eq == INDEX_NONE)
		{
			return false;
		}
		int32 End = Eq + 1;
		if (End < Text.Len() && Text[End] == TEXT('('))
		{
			int32 Depth = 0;
			bool bQuote = false;
			for (; End < Text.Len(); ++End)
			{
				const TCHAR C = Text[End];
				if (C == TEXT('"')) bQuote = !bQuote;
				if (bQuote) continue;
				if (C == TEXT('(')) ++Depth;
				if (C == TEXT(')') && --Depth == 0) { ++End; break; }
			}
		}
		else if (End < Text.Len() && Text[End] == TEXT('"'))
		{
			End = Text.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, End + 1) + 1;
		}
		else
		{
			while (End < Text.Len() && Text[End] != TEXT(',') && Text[End] != TEXT(')')) ++End;
		}
		Text = Text.Left(Eq + 1) + NewValue + Text.Mid(End);
		return true;
	}

	void AddResearchNode(UWorld* World)
	{
		if (bTreeEdited)
		{
			return;
		}
		TSubclassOf<UFGResearchTree> TreeClass = LoadClass<UFGResearchTree>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTree_XMas.BPD_ResearchTree_XMas_C"));
		if (!TreeClass)
		{
			HC_LOG("research: FICSMAS tree class not found");
			return;
		}
		TArray<UFGResearchTreeNode*> Nodes = UFGResearchTree::GetNodes(TreeClass);
		HC_LOG("research: FICSMAS tree has %d nodes", Nodes.Num());
		FStructProperty* DataProp = nullptr;
		FString ParentText;
		UFGResearchTreeNode* Parent = nullptr;
		for (UFGResearchTreeNode* N : Nodes)
		{
			if (!N)
			{
				continue;
			}
			DataProp = FindFProperty<FStructProperty>(N->GetClass(), TEXT("mNodeDataStruct"));
			if (!DataProp)
			{
				continue;
			}
			FString Text;
			DataProp->ExportText_InContainer(0, Text, N, N, N, PPF_None);
			HC_LOG("research node: %s", *Text);
			TSubclassOf<UFGSchematic> S = N->GetNodeSchematic();
			if (S && S->GetName().Contains(TEXT("Research_XMas_5")))
			{
				Parent = N;
				ParentText = Text;
			}
		}
		if (!Parent || !DataProp)
		{
			HC_LOG("research: parent node Research_XMas_5 not found");
			return;
		}
		UFGResearchTreeNode* NewNode = DuplicateObject<UFGResearchTreeNode>(Parent, Parent->GetOuter());
		FString Text = ParentText;
		const FString ParentSchematic = Parent->GetNodeSchematic()->GetPathName();
		const FString OurSchematic = UHandheldSchematic::StaticClass()->GetPathName();
		ReplaceField(Text, TEXT("Schematic_"), FString::Printf(TEXT("\"%s\""), *OurSchematic));
		ReplaceField(Text, TEXT("Parents_"), FString::Printf(TEXT("(\"%s\")"), *ParentSchematic));
		ReplaceField(Text, TEXT("ChildrenAndRoads_"), TEXT("()"));
		ReplaceField(Text, TEXT("NodesToUnhide_"), TEXT("()"));
		ReplaceField(Text, TEXT("UnhiddenBy_"), TEXT("()"));
		HC_LOG("research: new node text: %s", *Text);
		DataProp->ImportText_InContainer(*Text, NewNode, NewNode, PPF_None);
		Nodes.Add(NewNode);
		UFGResearchTree::SetNodes(TreeClass, Nodes);
		bTreeEdited = true;
		HC_LOG("research: added node (now %d nodes)", Nodes.Num());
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
	Registry->RegisterSchematic(ModReference, UHandheldSchematic::StaticClass());
	HC_LOG("registered schematic and recipe in %s", *World->GetName());
	AddResearchNode(World);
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
