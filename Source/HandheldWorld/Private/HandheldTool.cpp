#include "HandheldTool.h"

#include "CharacterAnimationTypes.h"
#include "Components/SceneComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

int32 AHandheldTool::UsePressCount = 0;
int32 AHandheldTool::StylePressCount = 0;

AHandheldTool::AHandheldTool()
{
	// Equip() attaches the root component; a pure C++ equipment needs its own or it crashes.
	USceneComponent* Scene = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Scene);

	static ConstructorHelpers::FObjectFinder<UAnimMontage> EquipAnim(TEXT("/Game/FactoryGame/Character/Player/Animation/FirstPerson/OneHandEquipmentEquip_01_Montage.OneHandEquipmentEquip_01_Montage"));
	if (EquipAnim.Succeeded())
	{
		FFGWeightedEquipmentMontage Montage;
		Montage.Montage_1P = EquipAnim.Object;
		mEquipMontage.Montages.Add(Montage);
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/FactoryGame/Character/Player/Animation/FirstPerson/OneHandEquipmentIdle_01.OneHandEquipmentIdle_01"));
	if (IdleAnim.Succeeded())
	{
		// Private in the base class; set by name. It keeps the hand raised, as the medkit does.
		if (FObjectProperty* Prop = FindFProperty<FObjectProperty>(AFGEquipment::StaticClass(), TEXT("mIdlePoseAnimation")))
		{
			Prop->SetObjectPropertyValue_InContainer(this, IdleAnim.Object);
		}
	}

	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mArmAnimation = EArmEquipment::AE_Generic1Hand;
	mNeedsDefaultEquipmentMappingContext = true;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire) | static_cast<uint8>(EDefaultEquipmentAction::SecondaryFire);
}

void AHandheldTool::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent ActionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(Action, ActionEvent);
	if (Action == EDefaultEquipmentAction::PrimaryFire && ActionEvent == EDefaultEquipmentActionEvent::Pressed)
	{
		++UsePressCount;
	}
	if (Action == EDefaultEquipmentAction::SecondaryFire && ActionEvent == EDefaultEquipmentActionEvent::Pressed)
	{
		++StylePressCount;
	}
}

UHandheldDescriptor::UHandheldDescriptor()
{
	mEquipmentClass = AHandheldTool::StaticClass();
	mDisplayName = FText::FromString(TEXT("FICSMAS Miniature"));
	mDescription = FText::FromString(TEXT("A miniature of the world around you. Snow globe in winter, hologram map otherwise. Primary fire to navigate it."));
	mAbbreviatedDisplayName = FText::FromString(TEXT("MINI"));
	mStackSize = EStackSize::SS_ONE;
	mForm = EResourceForm::RF_SOLID;
	mCanBeDiscarded = true;
	// PostLoad fills this cache but never runs for native classes; 0 makes the inventory refuse the item.
	mCachedStackSize = 1;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Globe(TEXT("/Game/FactoryGame/Events/Christmas/Art/HubFicsmas/Mesh/SM_SnowGlobe_01.SM_SnowGlobe_01"));
	if (Globe.Succeeded())
	{
		mConveyorMesh = Globe.Object; // what the dropped item looks like
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> Icon(TEXT("/Game/FactoryGame/Events/Christmas/Parts/UI/IconDesc_Snow_256.IconDesc_Snow_256"));
	if (Icon.Succeeded())
	{
		mSmallIcon = Icon.Object;
		mPersistentBigIcon = Icon.Object;
	}
}
