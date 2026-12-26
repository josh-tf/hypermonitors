#pragma once
#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "FGBuildCategory.h"
#include "FGBuildSubCategory.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "ItemAmount.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Hypermonitors.generated.h"

/** Build menu entry; one child per building. Filled in at startup (SetUp in Hypermonitors.cpp). */
UCLASS()
class HYPERMONITORS_API UHypermonitorsDescriptor : public UFGBuildingDescriptor
{
    GENERATED_BODY()
  public:
    /** Named as the building, and placed Order after the game's Conveyor Throughput Monitor in the build menu. */
    void Setup(TSubclassOf<class AFGBuildable> Buildable, UClass *VanillaDescriptor, UTexture2D *Small, UTexture2D *Big, float Order);
    /** Into the shared Hyper tab, or back to the inline place Setup copied from the vanilla building. */
    void PlaceInMenu(bool InHyperTab);

  private:
    UPROPERTY(Transient)
    TSubclassOf<UFGCategory> InlineCategory;
    UPROPERTY(Transient)
    TArray<TSubclassOf<UFGCategory>> InlineSubCategories;
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsMonitorDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsSensorDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsScreenDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsLargeScreenDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsHugeScreenDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsGiantScreenDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsStripScreenDescriptor : public UHypermonitorsDescriptor
{
    GENERATED_BODY()
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsRecipe : public UFGRecipe
{
    GENERATED_BODY()
  public:
    UHypermonitorsRecipe();
    void Setup(TSubclassOf<UFGItemDescriptor> Descriptor, const TArray<FItemAmount> &Cost)
    {
        mProduct = {FItemAmount(Descriptor, 1)};
        mIngredients = Cost;
    }
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsMonitorRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsSensorRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsScreenRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsLargeScreenRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsHugeScreenRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsGiantScreenRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};
UCLASS()
class HYPERMONITORS_API UHypermonitorsStripScreenRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsUnlock : public UFGUnlockRecipe
{
    GENERATED_BODY()
  public:
    void Add(TSubclassOf<UFGRecipe> Recipe) { mRecipes.AddUnique(Recipe); } // the game's AddRecipe is editor only
    const TArray<TSubclassOf<UFGRecipe>> &Recipes() const { return mRecipes; }
};

/** A MAM research; Blueprint children are the nodes of ResearchTree_Hypermonitors (scripts/make-assets.py). */
UCLASS(Blueprintable)
class HYPERMONITORS_API UHypermonitorsSchematic : public UFGSchematic
{
    GENERATED_BODY()
  public:
    UHypermonitorsSchematic();
    void Setup(const FText &Name, const FText &Description, const TArray<FItemAmount> &Cost, UTexture2D *Icon);
};

/** The shared "Hyper" build menu tab (pause menu > Mods > Hypermonitors). Hyperbelt, Hyperpipes, Hyperspawner and Hyperdepot
 *  define the same tab; all use the first one loaded, ours last (HyperTab in Hypermonitors.cpp), so one tab holds whichever are
 *  installed. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsHyperCategory : public UFGBuildCategory
{
    GENERATED_BODY()
  public:
    UHypermonitorsHyperCategory();
};

/** Hypermonitors' section in the Hyper tab, after the other mods' (1 to 5). Inline, the buildings sit in the game's Monitoring. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsSubCategory : public UFGBuildSubCategory
{
    GENERATED_BODY()
  public:
    UHypermonitorsSubCategory();
};

/** Client-side preferences (pause menu > Mods): where the build menu shows our buildings. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsConfig : public UModConfiguration
{
    GENERATED_BODY()
  public:
    UHypermonitorsConfig();
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsGameInstanceModule : public UGameInstanceModule
{
    GENERATED_BODY()
  public:
    UHypermonitorsGameInstanceModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

  private:
    /** Applies the "Show in the Hyper tab" setting; bound to its change so the build menu follows at once. */
    UFUNCTION()
    void PlaceInMenu();
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
  public:
    UHypermonitorsWorldModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
    /** Server. A save that did the research before an update added buildings to it gets those too. */
    static void UnlockAdded(UWorld *World);
};
