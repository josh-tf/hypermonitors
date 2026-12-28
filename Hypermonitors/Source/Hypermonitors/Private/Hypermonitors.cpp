// The module, and what makes the buildings buildable: build menu entries, recipes, MAM research and the Hyper tab.
#include "Hypermonitors.h"
#include "Brushes/SlateImageBrush.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "FGRecipeManager.h"
#include "FGResearchTree.h"
#include "FGSchematicManager.h"
#include "HypermonitorsBuildings.h"
#include "HypermonitorsHandheld.h"
#include "HypermonitorsSubsystem.h"
#include "HypermonitorsTypes.h"
#include "Internationalization/StringTableRegistry.h"
#include "Modules/ModuleManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY(LogHypermonitors);

// Text that make-assets.py puts in assets. Python can only give an asset fixed English or a string table entry,
// so it names these, and they are translated with the rest.
class FHypermonitorsModule : public FDefaultGameModuleImpl
{
    virtual void StartupModule() override
    {
        LOCTABLE_NEW("Hypermonitors", "Hypermonitors");
        LOCTABLE_SETSTRING("Hypermonitors", "ResearchTree", "Hypermonitors");
        LOCTABLE_SETSTRING("Hypermonitors", "ResearchTreeBefore", "See what your factory is doing.");
        LOCTABLE_SETSTRING("Hypermonitors", "ResearchTreeAfter", "Monitors for belts, pipes, machines and power, and screens that list them all.");
    }
    virtual void ShutdownModule() override { FStringTableRegistry::Get().UnregisterStringTable("Hypermonitors"); }
};
IMPLEMENT_MODULE(FHypermonitorsModule, Hypermonitors)

namespace HypermonitorsSetup
{
/** Keeps what only our class defaults point at loaded: those may be in the engine's permanent pool, whose references the
 *  garbage collector does not follow. */
template <typename T> T *Keep(T *Object)
{
    if (Object)
        Object->AddToRoot();
    return Object;
}

UClass *Load(const TCHAR *Asset) { return LoadClass<UObject>(nullptr, *FString::Printf(TEXT("/Hypermonitors/%s.%s_C"), Asset, Asset)); }

UTexture2D *Icon(const TCHAR *Name, int32 Size)
{
    const FString Asset = FString::Printf(TEXT("T_Hypermonitors%s_%d"), Name, Size);
    return Keep(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Hypermonitors/Icons/%s.%s"), *Asset, *Asset), nullptr, LOAD_NoWarn));
}

TArray<FItemAmount> Items(std::initializer_list<TPair<const TCHAR *, int32>> List)
{
    TArray<FItemAmount> Result;
    for (const auto &[Name, Amount] : List)
        if (UClass *Item = Keep(LoadClass<UFGItemDescriptor>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Resource/Parts/%s/Desc_%s.Desc_%s_C"), Name, Name, Name))))
            Result.Add(FItemAmount(Item, Amount));
        else
            UE_LOG(LogHypermonitors, Error, TEXT("No such item: %s; left out of a cost"), Name);
    return Result;
}

// The MAM researches, in the tree's order (scripts/make-assets.py has the same names).
const TCHAR *const Researches[] = {TEXT("Research_HypermonitorsFlow"), TEXT("Research_HypermonitorsScreens")};

// Names, descriptions, costs and unlocks onto the class defaults.
void SetUp()
{
    // Cheap, and all from iron and copper: this is for the first factories too.
    struct FResearch
    {
        FText Name, Description;
        TArray<FItemAmount> Cost;
        const TCHAR *Icon;
    };
    const FResearch Research[] = {
        {NSLOCTEXT("Hypermonitors", "ResearchFlow", "Flow Monitoring"),
         NSLOCTEXT("Hypermonitors", "ResearchFlowInfo", "Unlocks the Inline Monitor and the Sensor, which read belts, pipes, machines, storage and power."),
         Items({{TEXT("IronPlateReinforced"), 10}, {TEXT("Cable"), 50}, {TEXT("Wire"), 100}}), TEXT("Monitor")},
        {NSLOCTEXT("Hypermonitors", "ResearchScreens", "Monitor Screens"),
         NSLOCTEXT("Hypermonitors", "ResearchScreensInfo", "Unlocks five sizes of screen that list your monitors and sensors, and the Handheld Monitor."),
         Items({{TEXT("IronPlateReinforced"), 20}, {TEXT("CopperSheet"), 50}, {TEXT("Cable"), 100}}), TEXT("Screen")},
    };
    static_assert(UE_ARRAY_COUNT(Research) == UE_ARRAY_COUNT(Researches));
    UHypermonitorsUnlock *Unlocks[UE_ARRAY_COUNT(Researches)] = {};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Researches); ++Index)
    {
        UClass *Class = Keep(Load(Researches[Index]));
        if (!Class)
        {
            UE_LOG(LogHypermonitors, Error, TEXT("Could not load %s; what it unlocks stays locked"), Researches[Index]);
            continue;
        }
        const FResearch &Info = Research[Index];
        Class->GetDefaultObject<UHypermonitorsSchematic>()->Setup(Info.Name, Info.Description, Info.Cost, Icon(Info.Icon, 512));
        Unlocks[Index] = Cast<UHypermonitorsUnlock>(UFGSchematic::GetUnlocks(Class)[0]);
    }

    struct FPart
    {
        TSubclassOf<AFGBuildable> Buildable;
        TSubclassOf<UHypermonitorsDescriptor> Descriptor;
        TSubclassOf<UHypermonitorsRecipe> Recipe;
        const TCHAR *Icon;
        int32 Research;
        TArray<FItemAmount> Cost;
    };
    const FPart Parts[] = {
        {AHypermonitorsMonitor::StaticClass(), UHypermonitorsMonitorDescriptor::StaticClass(), UHypermonitorsMonitorRecipe::StaticClass(), TEXT("Monitor"), 0,
         Items({{TEXT("IronPlateReinforced"), 1}, {TEXT("Cable"), 4}, {TEXT("Wire"), 10}})},
        {AHypermonitorsSensor::StaticClass(), UHypermonitorsSensorDescriptor::StaticClass(), UHypermonitorsSensorRecipe::StaticClass(), TEXT("Sensor"), 0,
         Items({{TEXT("IronPlate"), 2}, {TEXT("Cable"), 2}})},
        {AHypermonitorsScreen::StaticClass(), UHypermonitorsScreenDescriptor::StaticClass(), UHypermonitorsScreenRecipe::StaticClass(), TEXT("Screen"), 1,
         Items({{TEXT("IronPlateReinforced"), 4}, {TEXT("CopperSheet"), 10}, {TEXT("Cable"), 10}})},
        {AHypermonitorsLargeScreen::StaticClass(), UHypermonitorsLargeScreenDescriptor::StaticClass(), UHypermonitorsLargeScreenRecipe::StaticClass(), TEXT("ScreenLarge"), 1,
         Items({{TEXT("IronPlateReinforced"), 8}, {TEXT("CopperSheet"), 25}, {TEXT("Cable"), 25}})},
        {AHypermonitorsHugeScreen::StaticClass(), UHypermonitorsHugeScreenDescriptor::StaticClass(), UHypermonitorsHugeScreenRecipe::StaticClass(), TEXT("ScreenHuge"), 1,
         Items({{TEXT("IronPlateReinforced"), 32}, {TEXT("CopperSheet"), 100}, {TEXT("Cable"), 100}})},
        {AHypermonitorsGiantScreen::StaticClass(), UHypermonitorsGiantScreenDescriptor::StaticClass(), UHypermonitorsGiantScreenRecipe::StaticClass(), TEXT("ScreenGiant"), 1,
         Items({{TEXT("IronPlateReinforced"), 64}, {TEXT("CopperSheet"), 250}, {TEXT("Cable"), 250}})},
        {AHypermonitorsStripScreen::StaticClass(), UHypermonitorsStripScreenDescriptor::StaticClass(), UHypermonitorsStripScreenRecipe::StaticClass(), TEXT("ScreenStrip"), 1,
         Items({{TEXT("IronPlateReinforced"), 3}, {TEXT("CopperSheet"), 8}, {TEXT("Cable"), 8}})},
    };
    UClass *Vanilla = Keep(LoadClass<UFGItemDescriptor>(
        nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/ConveyorMonitor/Desc_ConveyorMonitor.Desc_ConveyorMonitor_C")));
    float Order = 0.f;
    for (const FPart &Part : Parts)
    {
        Part.Descriptor->GetDefaultObject<UHypermonitorsDescriptor>()->Setup(Part.Buildable, Vanilla, Icon(Part.Icon, 256), Icon(Part.Icon, 512), Order += 0.01f);
        Part.Recipe->GetDefaultObject<UHypermonitorsRecipe>()->Setup(Part.Descriptor, Part.Cost);
        if (UHypermonitorsUnlock *Unlock = Unlocks[Part.Research])
            Unlock->Add(Part.Recipe);
    }

    AHypermonitorsHandheld::SetUp();
    GetMutableDefault<UHypermonitorsHandheldDescriptor>()->Setup(Icon(TEXT("Handheld"), 256), Icon(TEXT("Handheld"), 512));
    GetMutableDefault<UHypermonitorsHandheldRecipe>()->Setup(UHypermonitorsHandheldDescriptor::StaticClass(), Items({{TEXT("IronPlateReinforced"), 4}, {TEXT("CopperSheet"), 5}, {TEXT("Cable"), 10}}));
    if (Unlocks[1])
        Unlocks[1]->Add(UHypermonitorsHandheldRecipe::StaticClass());
}

// The shared Hyper build menu tab. The mods before ours each define one and take the first of these that is loaded, so every
// installed mod lands in the same tab. They don't know Hypermonitors, so ours is last, for when none is.
constexpr float TabPriority = 3.5f; // between Logistics (3) and Organization (4)
const TCHAR *const TabKey = TEXT("HyperTab");
UClass *HyperTab()
{
    for (const TCHAR *Path : {TEXT("/Script/Hyperbelt.HyperbeltHyperCategory"), TEXT("/Script/Hyperpipes.HyperpipesHyperCategory"),
                              TEXT("/Script/Hyperspawner.HyperspawnerHyperCategory"), TEXT("/Script/Hyperdepot.HyperdepotHyperCategory")})
        if (UClass *Tab = FindObject<UClass>(nullptr, Path))
            return Tab;
    return UHypermonitorsHyperCategory::StaticClass();
}
UConfigPropertyBool *TabSetting(const UGameInstance *Instance)
{
    auto *Manager = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
    auto *Root = Manager ? Manager->GetConfigurationRootSection(FConfigId{TEXT("Hypermonitors"), FString()}) : nullptr;
    auto *Found = Root ? Root->SectionProperties.Find(TabKey) : nullptr;
    return Found ? Cast<UConfigPropertyBool>(*Found) : nullptr;
}
} // namespace HypermonitorsSetup

void UHypermonitorsDescriptor::Setup(TSubclassOf<AFGBuildable> Buildable, UClass *VanillaDescriptor, UTexture2D *Small, UTexture2D *Big, float Order)
{
    mBuildableClass = Buildable;
    mUseDisplayNameAndDescription = true;
    mDisplayName = Buildable.GetDefaultObject()->mDisplayName;
    mDescription = Buildable.GetDefaultObject()->mDescription;
    mSmallIcon = Small;
    mPersistentBigIcon = Big;
    if (!VanillaDescriptor)
        return;
    for (const TCHAR *Name : {TEXT("mCategory"), TEXT("mSubCategories"), TEXT("mMenuPriority")})
        if (const FProperty *Property = UFGItemDescriptor::StaticClass()->FindPropertyByName(Name))
            Property->CopyCompleteValue_InContainer(this, VanillaDescriptor->GetDefaultObject());
    mMenuPriority += Order;
    InlineCategory = mCategory;
    InlineSubCategories = mSubCategories;
}

void UHypermonitorsDescriptor::PlaceInMenu(bool InHyperTab)
{
    if (!InlineCategory)
        return;
    mCategory = InHyperTab ? HypermonitorsSetup::HyperTab() : InlineCategory.Get();
    if (InHyperTab)
        mSubCategories = {UHypermonitorsSubCategory::StaticClass()};
    else
        mSubCategories = InlineSubCategories;
}

UHypermonitorsRecipe::UHypermonitorsRecipe()
{
    mManufactoringDuration = 1;
    mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C"))));
}

UHypermonitorsSchematic::UHypermonitorsSchematic()
{
    mType = ESchematicType::EST_MAM;
    mTimeToComplete = 3.f;
    mUnlocks.Add(CreateDefaultSubobject<UHypermonitorsUnlock>(TEXT("Recipes")));
}

void UHypermonitorsSchematic::Setup(const FText &Name, const FText &Description, const TArray<FItemAmount> &Cost, UTexture2D *Icon)
{
    mDisplayName = Name;
    mDescription = Description;
    mCost = Cost;
    mSmallSchematicIcon = Icon;
    mSchematicIcon.SetResourceObject(Icon);
    mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);
}

UHypermonitorsHyperCategory::UHypermonitorsHyperCategory()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "HyperTab", "Hyper");
    mMenuPriority = HypermonitorsSetup::TabPriority;
    if (auto *Texture = HypermonitorsSetup::Keep(LoadObject<UTexture2D>(nullptr, TEXT("/Hypermonitors/Icons/T_HyperCategory_128.T_HyperCategory_128"), nullptr, LOAD_NoWarn)))
        mCategoryIcon = FSlateImageBrush(Texture, FVector2D(128, 128));
}

UHypermonitorsSubCategory::UHypermonitorsSubCategory()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "Section", "Hypermonitors");
    mMenuPriority = 60.f; // after Hyperdrones' (50, 51), before Hypermachines' sink (70)
}

UHypermonitorsConfig::UHypermonitorsConfig()
{
    ConfigId = FConfigId{TEXT("Hypermonitors"), FString()};
    DisplayName = NSLOCTEXT("Hypermonitors", "ConfigName", "Hypermonitors");
    Description = NSLOCTEXT("Hypermonitors", "ConfigDescription", "Your own game's preferences; they change nothing for other players.");
    // SML only draws its Blueprint property classes (the native ones draw an empty panel), as Teleport Logistics found.
    static ConstructorHelpers::FClassFinder<UConfigPropertySection> SectionClass(TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection"));
    static ConstructorHelpers::FClassFinder<UConfigPropertyBool> BoolClass(TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyBool"));
    auto *Section = Cast<UConfigPropertySection>(CreateDefaultSubobject(TEXT("RootSection"), UConfigPropertySection::StaticClass(),
                                                                         SectionClass.Succeeded() ? SectionClass.Class.Get() : UConfigPropertySection::StaticClass(), true, false));
    if (auto *Layout = Cast<UCP_Section>(Section))
        Layout->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
    // Owned by the section, not by this: SML copies only what the section owns, and a setting finds its way to SML's save
    // through its owners (Hyperdepot found it was otherwise never saved).
    auto *Tab = NewObject<UConfigPropertyBool>(Section, BoolClass.Succeeded() ? BoolClass.Class.Get() : UConfigPropertyBool::StaticClass(),
                                               TEXT("HyperTab"), Section->GetMaskedFlags(RF_PropagateToSubObjects));
    Tab->DisplayName = NSLOCTEXT("Hypermonitors", "HyperTabName", "Show in the Hyper build menu tab");
    Tab->Tooltip = NSLOCTEXT("Hypermonitors", "HyperTabTip",
                             "Off: monitors, sensors and screens sit in the Logistics tab, just after the game's own belt monitor.\n\nOn: they move to "
                             "their own Hyper tab, which the other Hyper mods share when installed.");
    Tab->DefaultValue = Tab->Value = false;
    Section->SectionProperties.Add(HypermonitorsSetup::TabKey, Tab);
    RootSection = Section;
}

UHypermonitorsGameInstanceModule::UHypermonitorsGameInstanceModule()
{
    bRootModule = true;
    ModConfigurations.Add(UHypermonitorsConfig::StaticClass());
    RemoteCallObjects.Add(UHypermonitorsRemoteCallObject::StaticClass());
}

void UHypermonitorsGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::CONSTRUCTION)
    {
        // Costs go on in this first phase, before ContentLib's recipe and schematic patches (its Blueprint module applies them in
        // this same phase, and SML runs C++ modules first). Any later and ours would overwrite them.
        HypermonitorsSetup::SetUp();
    }
    Super::DispatchLifecycleEvent(Phase);
    if (Phase != ELifecyclePhase::POST_INITIALIZATION)
        return;
    // Every mod's tab class exists by now, so HyperTab() picks the same one in all of them.
    if (auto *Tab = HypermonitorsSetup::TabSetting(GetGameInstance()))
        Tab->OnPropertyValueChanged.AddUniqueDynamic(this, &UHypermonitorsGameInstanceModule::PlaceInMenu);
    PlaceInMenu();
}

void UHypermonitorsGameInstanceModule::PlaceInMenu()
{
    const UConfigPropertyBool *Setting = HypermonitorsSetup::TabSetting(GetGameInstance());
    const bool InTab = Setting && Setting->Value;
    for (UClass *Descriptor : {UHypermonitorsMonitorDescriptor::StaticClass(), UHypermonitorsSensorDescriptor::StaticClass(),
                               UHypermonitorsScreenDescriptor::StaticClass(), UHypermonitorsLargeScreenDescriptor::StaticClass(),
                               UHypermonitorsHugeScreenDescriptor::StaticClass(), UHypermonitorsGiantScreenDescriptor::StaticClass(), UHypermonitorsStripScreenDescriptor::StaticClass()})
        Descriptor->GetDefaultObject<UHypermonitorsDescriptor>()->PlaceInMenu(InTab);
    UE_LOG(LogHypermonitors, Display, TEXT("Build menu: %s (tab %s)"), InTab ? TEXT("Hyper tab") : TEXT("inline"), *GetNameSafe(HypermonitorsSetup::HyperTab()));
}

UHypermonitorsWorldModule::UHypermonitorsWorldModule()
{
    bRootModule = true;
    ModSubsystems.Add(AHypermonitorsSubsystem::StaticClass());
}

void UHypermonitorsWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::CONSTRUCTION)
    {
        // Before SML registers this module's content: the MAM tree and its research.
        if (UClass *Tree = HypermonitorsSetup::Load(TEXT("ResearchTree_Hypermonitors")))
        {
            mResearchTrees.AddUnique(Tree);
            if (auto *Brush = FindFProperty<FStructProperty>(UFGResearchTree::StaticClass(), TEXT("mResearchTreeIcon")))
            {
                FSlateBrush *Value = Brush->ContainerPtrToValuePtr<FSlateBrush>(Tree->GetDefaultObject());
                Value->SetResourceObject(HypermonitorsSetup::Icon(TEXT("Monitor"), 512));
                Value->ImageSize = FVector2D(256.f, 256.f);
            }
        }
        else
            UE_LOG(LogHypermonitors, Error, TEXT("Could not load the research tree; nothing can be unlocked"));
        for (const TCHAR *Asset : HypermonitorsSetup::Researches)
            if (UClass *Research = HypermonitorsSetup::Load(Asset))
                mSchematics.AddUnique(Research);
    }
    Super::DispatchLifecycleEvent(Phase);
}

void UHypermonitorsWorldModule::UnlockAdded(UWorld *World)
{
    auto *Schematics = AFGSchematicManager::Get(World);
    auto *Recipes = AFGRecipeManager::Get(World);
    for (const TCHAR *Asset : HypermonitorsSetup::Researches)
    {
        UClass *Research = HypermonitorsSetup::Load(Asset);
        if (!Schematics || !Recipes || !Research || !Schematics->IsSchematicPurchased(Research))
            continue;
        for (UFGUnlock *Each : UFGSchematic::GetUnlocks(Research))
            if (const auto *Unlock = Cast<UHypermonitorsUnlock>(Each))
                for (const TSubclassOf<UFGRecipe> &Recipe : Unlock->Recipes())
                    if (!Recipes->IsRecipeAvailable(Recipe))
                        Recipes->AddAvailableRecipe(Recipe);
    }
}
