#include "LaserPointerContent.h"

#include "CoreGlobals.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGCategory.h"
#include "FGRecipeManager.h"
#include "FGSchematicCategory.h"
#include "FGSchematicManager.h"
#include "LaserPointerEquipment.h"
#include "LaserPointerModule.h"
#include "Misc/CoreMiscDefines.h"
#include "Styling/SlateBrush.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "UObject/UObjectGlobals.h"

namespace
{
constexpr const TCHAR* kDescIronRodPath = TEXT("/Game/FactoryGame/Resource/Parts/IronRod/Desc_IronRod.Desc_IronRod_C");
constexpr const TCHAR* kDescWirePath = TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C");
constexpr const TCHAR* kWorkshopCompPath = TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C");
constexpr const TCHAR* kCatHandsPath = TEXT("/Game/FactoryGame/Resource/ItemCategories/Cat_Hands.Cat_Hands_C");
constexpr const TCHAR* kSCEquipmentPath = TEXT("/Game/FactoryGame/Schematics/SchematicCategories/SC_Equipment.SC_Equipment_C");
constexpr const TCHAR* kUnlockRecipeBPPath = TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C");

constexpr const TCHAR* kIcon256Path = TEXT("/LaserPointer/UI/T_Icon_LaserPointer_256.T_Icon_LaserPointer_256");
constexpr const TCHAR* kIcon512Path = TEXT("/LaserPointer/UI/T_Icon_LaserPointer_512.T_Icon_LaserPointer_512");
constexpr const TCHAR* kConveyorMeshPath = TEXT("/LaserPointer/Equipment/SM_LaserPointer.SM_LaserPointer");

UClass* LoadAndKeepClass(const TCHAR* ClassPath, UClass* ExpectedBase)
{
	if (IsRunningCommandlet())
	{
		return nullptr;
	}
	UClass* Loaded = StaticLoadClass(UObject::StaticClass(), nullptr, ClassPath);
	if (IsValid(Loaded) && (!ExpectedBase || Loaded->IsChildOf(ExpectedBase)))
	{
		FLaserPointerModule::KeepAssetAlive(Loaded);
		return Loaded;
	}
	return nullptr;
}

template <typename AssetType>
AssetType* LoadContentAsset(const TCHAR* AssetPath)
{
	if (IsRunningCommandlet())
	{
		return nullptr;
	}
	AssetType* Loaded = LoadObject<AssetType>(nullptr, AssetPath);
	if (IsValid(Loaded))
	{
		FLaserPointerModule::KeepAssetAlive(Loaded);
	}
	return Loaded;
}
} // namespace

UDesc_LaserPointer::UDesc_LaserPointer()
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = NSLOCTEXT("LaserPointer", "Desc_LaserPointer_Name", "Laser Pointer");
	mAbbreviatedDisplayName = NSLOCTEXT("LaserPointer", "Desc_LaserPointer_Abbr", "Laser");
	mDescription = NSLOCTEXT(
		"LaserPointer",
		"Desc_LaserPointer_Desc",
		"Handheld FICSIT precision laser pointer. Toggle the beam with [L] or Left-Click while equipped; operates independently of your flashlight and matches your Pioneer primary outfit color.");
	mStackSize = EStackSize::SS_ONE;
	mCachedStackSize = 1;
	mCanBeDiscarded = true;
	mRememberPickUp = false;
	mForm = EResourceForm::RF_SOLID;
	mMenuPriority = 15.0f;
	mEquipmentClass = AFGLaserPointerEquipment::StaticClass();
}

URecipe_LaserPointer::URecipe_LaserPointer()
{
	mDisplayNameOverride = false;
	mManufactoringDuration = 4.0f;
	mManualManufacturingMultiplier = 1.0f;
	mManufacturingMenuPriority = 15.0f;
}

USchematic_LaserPointer::USchematic_LaserPointer()
{
	mType = ESchematicType::EST_Custom;
	mDisplayName = NSLOCTEXT("LaserPointer", "Schematic_LaserPointer_Name", "Laser Pointer");
	mDescription = NSLOCTEXT(
		"LaserPointer",
		"Schematic_LaserPointer_Desc",
		"Unlocks the handheld Laser Pointer at the Equipment Workshop.");
	mTechTier = 0;
	mMenuPriority = 15.0f;
	mTimeToComplete = 0.0f;
	mIsPlayerSpecific = false;
}

void FLaserPointerContent::ConfigureContentCDOs()
{
	if (IsRunningCommandlet())
	{
		return;
	}

	if (AFGLaserPointerEquipment* EquipCDO = GetMutableDefault<AFGLaserPointerEquipment>())
	{
		EquipCDO->EnsureAssetsLoaded();
	}

	if (UDesc_LaserPointer* DescCDO = GetMutableDefault<UDesc_LaserPointer>())
	{
		DescCDO->mStackSize = EStackSize::SS_ONE;
		DescCDO->UpdateCachedStackSize();
		if (DescCDO->mCachedStackSize <= 0)
		{
			DescCDO->mCachedStackSize = 1;
		}
		DescCDO->mEquipmentClass = AFGLaserPointerEquipment::StaticClass();
		if (UClass* HandsCatClass = LoadAndKeepClass(kCatHandsPath, UFGCategory::StaticClass()))
		{
			DescCDO->mCategory = HandsCatClass;
		}

#if !UE_SERVER
		if (!IsRunningDedicatedServer())
		{
			if (UTexture2D* SmallIcon = LoadContentAsset<UTexture2D>(kIcon256Path))
			{
				DescCDO->mSmallIcon = SmallIcon;
			}
			if (UTexture2D* BigIcon = LoadContentAsset<UTexture2D>(kIcon512Path))
			{
				DescCDO->mPersistentBigIcon = BigIcon;
			}
			if (UStaticMesh* ConveyorMesh = LoadContentAsset<UStaticMesh>(kConveyorMeshPath))
			{
				for (const FStaticMaterial& MatSlot : ConveyorMesh->GetStaticMaterials())
				{
					FLaserPointerModule::KeepAssetAlive(MatSlot.MaterialInterface);
				}
				DescCDO->mConveyorMesh = ConveyorMesh;
			}
		}
#endif
	}

	if (URecipe_LaserPointer* RecipeCDO = GetMutableDefault<URecipe_LaserPointer>())
	{
		RecipeCDO->mIngredients.Reset();
		if (UClass* IronRodClass = LoadAndKeepClass(kDescIronRodPath, UFGItemDescriptor::StaticClass()))
		{
			RecipeCDO->mIngredients.Emplace(TSubclassOf<UFGItemDescriptor>(IronRodClass), 2);
		}
		if (UClass* WireClass = LoadAndKeepClass(kDescWirePath, UFGItemDescriptor::StaticClass()))
		{
			RecipeCDO->mIngredients.Emplace(TSubclassOf<UFGItemDescriptor>(WireClass), 4);
		}

		RecipeCDO->mProduct.Reset();
		RecipeCDO->mProduct.Emplace(TSubclassOf<UFGItemDescriptor>(UDesc_LaserPointer::StaticClass()), 1);

		RecipeCDO->mProducedIn.Reset();
		if (UClass* WorkshopClass = LoadAndKeepClass(kWorkshopCompPath, nullptr))
		{
			RecipeCDO->mProducedIn.Add(TSoftClassPtr<UObject>(WorkshopClass));
		}
	}

	if (USchematic_LaserPointer* SchemCDO = GetMutableDefault<USchematic_LaserPointer>())
	{
		if (UClass* CategoryClass = LoadAndKeepClass(kSCEquipmentPath, UFGSchematicCategory::StaticClass()))
		{
			SchemCDO->mSchematicCategory = CategoryClass;
		}

		UClass* UnlockClass = LoadAndKeepClass(kUnlockRecipeBPPath, UFGUnlockRecipe::StaticClass());
		if (!UnlockClass)
		{
			UnlockClass = UFGUnlockRecipe::StaticClass();
		}

		UFGUnlockRecipe* UnlockObj = nullptr;
		if (SchemCDO->mUnlocks.Num() == 1 && IsValid(SchemCDO->mUnlocks[0]) && SchemCDO->mUnlocks[0]->IsA(UnlockClass))
		{
			UnlockObj = Cast<UFGUnlockRecipe>(SchemCDO->mUnlocks[0]);
		}
		else
		{
			UnlockObj = NewObject<UFGUnlockRecipe>(SchemCDO, UnlockClass);
		}

		if (IsValid(UnlockObj))
		{
			FLaserPointerModule::KeepAssetAlive(UnlockObj);
			UnlockObj->mRecipes.Reset();
			UnlockObj->mRecipes.AddUnique(TSubclassOf<UFGRecipe>(URecipe_LaserPointer::StaticClass()));
			SchemCDO->mUnlocks.Reset();
			SchemCDO->mUnlocks.Add(UnlockObj);
		}

#if WITH_EDITORONLY_DATA
		SchemCDO->mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
#if !UE_SERVER
		if (!IsRunningDedicatedServer())
		{
			if (UTexture2D* BigTex = LoadContentAsset<UTexture2D>(kIcon512Path))
			{
				SchemCDO->mSchematicIcon.SetResourceObject(BigTex);
				SchemCDO->mSchematicIcon.DrawAs = ESlateBrushDrawType::Image;
				SchemCDO->mSchematicIcon.SetImageSize(FVector2f(256.0f, 256.0f));
			}
			if (UTexture2D* SmallTex = LoadContentAsset<UTexture2D>(kIcon256Path))
			{
				SchemCDO->mSmallSchematicIcon = SmallTex;
			}
		}
#endif
	}
}

void FLaserPointerContent::EnsureLaserPointerUnlocked(UWorld* World)
{
	if (IsRunningCommandlet() || !IsValid(World) || !World->IsGameWorld())
	{
		return;
	}

	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	if (IsValid(SchematicManager) && SchematicManager->HasAuthority())
	{
		const TSubclassOf<UFGSchematic> SchemClass(USchematic_LaserPointer::StaticClass());
		if (!SchematicManager->IsSchematicPurchased(SchemClass))
		{
			const ESchematicUnlockFlags UnlockFlags =
				ESchematicUnlockFlags::Force | ESchematicUnlockFlags::SuppressNarrativeMessages;
			SchematicManager->GiveAccessToSchematic(SchemClass, nullptr, UnlockFlags);
			UE_LOG(LogLaserPointer, Log, TEXT("LaserPointer schematic auto-unlocked cleanly."));
		}
	}

	AFGRecipeManager* RecipeManager = AFGRecipeManager::Get(World);
	if (IsValid(RecipeManager) && RecipeManager->HasAuthority())
	{
		const TSubclassOf<UFGRecipe> RecipeClass(URecipe_LaserPointer::StaticClass());
		if (!RecipeManager->IsRecipeAvailable(RecipeClass))
		{
			RecipeManager->AddAvailableRecipe(RecipeClass);
			UE_LOG(LogLaserPointer, Log, TEXT("LaserPointer recipe added to available recipes."));
		}
	}
}

ULaserPointerGameWorldModule::ULaserPointerGameWorldModule()
{
	bRootModule = true;
	mSchematics.AddUnique(USchematic_LaserPointer::StaticClass());
}

void ULaserPointerGameWorldModule::DispatchLifecycleEvent(const ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		FLaserPointerContent::ConfigureContentCDOs();
	}

	Super::DispatchLifecycleEvent(Phase);

	if (Phase == ELifecyclePhase::POST_INITIALIZATION)
	{
		FLaserPointerContent::EnsureLaserPointerUnlocked(GetWorld());
	}
}

ULaserPointerGameInstanceModule::ULaserPointerGameInstanceModule()
{
	bRootModule = true;
}

void ULaserPointerGameInstanceModule::DispatchLifecycleEvent(const ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		FLaserPointerContent::ConfigureContentCDOs();
	}

	Super::DispatchLifecycleEvent(Phase);
}
