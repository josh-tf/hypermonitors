// Pictures of the real windows and displays for the wiki (docs/wiki/images), drawn offscreen by Slate with made-up data.
// Does nothing without -WikiCapture=<folder>; item icons come from -WikiIcons=<folder of IconDesc_*_256.png>.
#if WITH_DEV_AUTOMATION_TESTS
#include "AssetCompilingManager.h"
#include "Buildables/FGBuildable.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/WorldSettings.h"
#include "HypermonitorsBoardEditor.h"
#include "HypermonitorsBuildings.h"
#include "HypermonitorsDisplay.h"
#include "HypermonitorsFaces.h"
#include "HypermonitorsGraph.h"
#include "HypermonitorsHandheld.h"
#include "HypermonitorsWidget.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Resources/FGItemDescriptor.h"
#include "Slate/WidgetRenderer.h"
#include "TimerManager.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SWrapBox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHypermonitorsWikiCaptureTest, "Hypermonitors.Wiki.Capture", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHypermonitorsWikiCaptureTest::RunTest(const FString &)
{
    using enum EHypermonitorsKind;
    using ES = EHypermonitorsStatus;
    using EM = EHypermonitorsMetric;
    using EF = EHypermonitorsFace;
    using EA = EHypermonitorsAlarm;
    FString Out, IconFolder;
    if (!FParse::Value(FCommandLine::Get(), TEXT("WikiCapture="), Out))
        return true;
    FParse::Value(FCommandLine::Get(), TEXT("WikiIcons="), IconFolder);
    UWorld *World = nullptr;
    for (const FWorldContext &Each : GEngine->GetWorldContexts())
        World = World ? World : Each.World();
    if (!TestNotNull(TEXT("A world"), World))
        return false;

    // Pixels: the whole picture; Crop: taken off each side of it.
    const auto Save = [&](const TSharedRef<SWidget> &Slate, const FString &Name, FVector2D Pixels, float Scale, int32 Crop = 0) {
        FWidgetRenderer Renderer(true, true);
        auto *Target = FWidgetRenderer::CreateTargetFor(Pixels, TF_Bilinear, true);
        TStrongObjectPtr<UTextureRenderTarget2D> Keep(Target);
        for (int32 Pass = 0; Pass < 6; ++Pass) // lists, wrapping and text that depends on size settle after the first few
        {
            Renderer.DrawWidget(Target, Slate, Scale, Pixels, .05f);
            FlushRenderingCommands();
            FAssetCompilingManager::Get().FinishAllCompilation(); // textures the drawing loaded, which otherwise wait for a frame
        }
        TArray<FColor> Data, Kept;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false); // still a gamma too light: magick in.png -set colorspace sRGB -colorspace RGB -set colorspace sRGB out.png
        Target->GameThread_GetRenderTargetResource()->ReadPixels(Data, Flags);
        const int32 W = Pixels.X, H = Pixels.Y;
        for (int32 Y = Crop; Y < H - Crop; ++Y)
            for (int32 X = Crop; X < W - Crop; ++X)
            {
                Data[Y * W + X].A = 255;
                Kept.Add(Data[Y * W + X]);
            }
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(W - 2 * Crop, H - 2 * Crop, Kept, PNG);
        TestTrue(FString::Printf(TEXT("Saved %s"), *Name), FFileHelper::SaveArrayToFile(PNG, *(Out / Name + TEXT(".png"))));
    };

    // The game's content is stubs here, so its names and icons are set on the class defaults.
    const auto Put = [this]<typename T>(UObject *On, const TCHAR *Name, const T &Value) {
        if (const FProperty *Property = On->GetClass()->FindPropertyByName(Name); TestNotNull(Name, Property))
            *Property->ContainerPtrToValuePtr<T>(On) = Value;
    };
    const auto Item = [&](const TCHAR *Path, const TCHAR *Name, const TCHAR *File, bool bFluid = false) -> TSubclassOf<UFGItemDescriptor> {
        const FString Asset = FPaths::GetBaseFilename(Path);
        UClass *Class = LoadClass<UFGItemDescriptor>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Resource/%s.%s_C"), Path, *Asset));
        UTexture2D *Icon = FImageUtils::ImportFileAsTexture2D(IconFolder / FString::Printf(TEXT("IconDesc_%s_256.png"), File));
        if (!TestNotNull(Path, Class) || !TestNotNull(File, Icon))
            return nullptr;
        Class->AddToRoot();
        Icon->AddToRoot();
        UObject *Default = Class->GetDefaultObject();
        CastFieldChecked<FBoolProperty>(Class->FindPropertyByName(TEXT("mUseDisplayNameAndDescription")))->SetPropertyValue_InContainer(Default, true);
        Put(Default, TEXT("mDisplayName"), FText::FromString(Name));
        Put(Default, TEXT("mSmallIcon"), TObjectPtr<UTexture2D>(Icon));
        Put(Default, TEXT("mPersistentBigIcon"), TObjectPtr<UTexture2D>(Icon));
        Put(Default, TEXT("mForm"), bFluid ? EResourceForm::RF_LIQUID : EResourceForm::RF_SOLID);
        return Class;
    };
    const auto Building = [&](const TCHAR *Path, const TCHAR *Name) -> TSubclassOf<AFGBuildable> {
        const FString Asset = FPaths::GetBaseFilename(Path);
        UClass *Class = LoadClass<AFGBuildable>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Buildable/Factory/%s.%s_C"), Path, *Asset));
        if (!TestNotNull(Path, Class))
            return nullptr;
        Class->AddToRoot();
        Class->GetDefaultObject<AFGBuildable>()->mDisplayName = FText::FromString(Name);
        return Class;
    };
    const auto Coal = Item(TEXT("RawResources/Coal/Desc_Coal"), TEXT("Coal"), TEXT("CoalOre")), Ore = Item(TEXT("RawResources/OreIron/Desc_OreIron"), TEXT("Iron Ore"), TEXT("iron_new")),
               Steel = Item(TEXT("Parts/SteelIngot/Desc_SteelIngot"), TEXT("Steel Ingot"), TEXT("SteelIngot")), Pipes = Item(TEXT("Parts/SteelPipe/Desc_SteelPipe"), TEXT("Steel Pipe"), TEXT("SteelPipe")),
               Beams = Item(TEXT("Parts/SteelPlate/Desc_SteelPlate"), TEXT("Steel Beam"), TEXT("SteelBeam")), Fuel = Item(TEXT("Parts/Fuel/Desc_LiquidFuel"), TEXT("Fuel"), TEXT("LiquidFuel_Pipe"), true),
               Plates = Item(TEXT("Parts/IronPlate/Desc_IronPlate"), TEXT("Iron Plate"), TEXT("IronPlates"));
    const auto BeltMk3 = Building(TEXT("ConveyorBeltMk3/Build_ConveyorBeltMk3"), TEXT("Conveyor Belt Mk.3")), Foundry = Building(TEXT("FoundryMk1/Build_FoundryMk1"), TEXT("Foundry")),
               Constructor = Building(TEXT("ConstructorMk1/Build_ConstructorMk1"), TEXT("Constructor")), Store = Building(TEXT("StorageContainerMk2/Build_StorageContainerMk2"), TEXT("Industrial Storage Container")),
               Box = Building(TEXT("StorageContainerMk1/Build_StorageContainerMk1"), TEXT("Storage Container")), Pole = Building(TEXT("PowerPoleMk1/Build_PowerPoleMk1"), TEXT("Power Pole Mk.1")),
               Plant = Building(TEXT("GeneratorFuel/Build_GeneratorFuel"), TEXT("Fuel-Powered Generator")), TankBuilding = Building(TEXT("IndustrialFluidContainer/Build_IndustrialTank"), TEXT("Industrial Fluid Buffer")),
               Battery = Building(TEXT("PowerStorage/Build_PowerStorageMk1"), TEXT("Power Storage")), Port = Building(TEXT("DroneStation/Build_DroneStation"), TEXT("Drone Port"));

    // A coal line that brings too little, and what follows from it.
    TArray<FHypermonitorsRow> All;
    const FString SteelNet = TEXT("Steel"), PowerNet = TEXT("Power");
    const auto Row = [&](const TCHAR *Name, const FString &Network, EHypermonitorsKind Kind, TSubclassOf<AFGBuildable> On, TSubclassOf<UFGItemDescriptor> Of, float Value, float Max, float Extra = 0.f, ES Status = ES::None) -> FHypermonitorsRow & {
        FHypermonitorsRow &New = All.AddDefaulted_GetRef();
        New.Id = All.Num();
        New.Name = Name;
        New.Network = Network;
        FHypermonitorsReading &R = New.Reading;
        R.Kind = Kind;
        R.Target = On;
        R.Item = Of;
        R.Value = R.Base = Value;
        R.Max = R.BaseMax = Max;
        R.Extra = Extra;
        R.Status = Status;
        return New;
    };
    // Ten minutes that end at To.
    const auto Past = [](float From, float To, float Wobble) {
        TArray<float> Values;
        for (int32 At = 0; At < 60; ++At)
        {
            const float Way = FMath::SmoothStep(18.f, 44.f, float(At));
            Values.Add(FMath::Lerp(From, To, Way) + (At == 59 ? 0.f : Wobble * (FMath::Sin(At * 1.7f) * .4f + FMath::Sin(At * .31f + 2.f) * .6f)));
        }
        return Values;
    };
    All.Reserve(64);
    FHypermonitorsRow &CoalFeed = Row(TEXT("Coal feed"), SteelNet, Belt, BeltMk3, Coal, 96, 270);
    CoalFeed.Reading.Alarm = EA::Low;
    CoalFeed.Face = EF::Graph;
    CoalFeed.History = Past(182, 96, 7);
    FHypermonitorsRow &IngotStore = Row(TEXT("Ingot store"), SteelNet, Storage, Store, Steel, 3120, 4800, -54);
    Row(TEXT("Ingots out"), SteelNet, Belt, BeltMk3, Steel, 96, 270);
    Row(TEXT("Iron ore feed"), SteelNet, Belt, BeltMk3, Ore, 180, 270);
    Row(TEXT(""), SteelNet, Machine, Constructor, Pipes, 20, 20, 4, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Constructor, Pipes, 20, 20, 4, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Constructor, Beams, 15, 15, 4, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Constructor, Beams, 7.5f, 15, 4, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Foundry, Steel, 45, 45, 16, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Foundry, Steel, 45, 45, 16, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Foundry, Steel, 6, 45, 16, ES::Running);
    Row(TEXT(""), SteelNet, Machine, Foundry, Steel, 0, 45, .1f, ES::NoInput);
    const TArray<FHypermonitorsRow> SteelRows = All;
    Row(TEXT("Battery bank"), PowerNet, PowerStorage, Battery, nullptr, 72, 100, 40);
    FHypermonitorsRow &Gen = Row(TEXT("Fuel Generator 1"), PowerNet, Generator, Plant, Fuel, 167.5f, 250, 0, ES::Running);
    Gen.History = Past(142, 167.5f, 9);
    Row(TEXT("Fuel tank"), PowerNet, Tank, TankBuilding, Fuel, 1560, 2400, 13);
    FHypermonitorsRow &MainGrid = Row(TEXT("Main grid"), PowerNet, Grid, Pole, nullptr, 1340, 2000, 1340);
    MainGrid.Face = EF::Graph;
    MainGrid.History = Past(1130, 1340, 60);
    TArray<FHypermonitorsRow> PowerRows(All.GetData() + SteelRows.Num(), All.Num() - SteelRows.Num());
    FHypermonitorsRow &Drones = Row(TEXT("Iron Hub port"), FString(), DronePort, Port, Plates, 84, 0, 148, ES::Flying);
    Drones.Reading.Away = 640;
    Drones.Reading.Place = TEXT("North Coast");
    Drones.Face = EF::Sign;

    // Displays.
    const auto Shoot = [&](const TCHAR *Name, FVector2D SizeCm, const TFunction<void(UHypermonitorsDisplay &)> &Set, bool bHandheld = false) {
        TStrongObjectPtr<UHypermonitorsDisplay> Display(NewObject<UHypermonitorsDisplay>(World->GetWorldSettings(), NAME_None, RF_Transient));
        const FVector2D Pixels = (SizeCm * FHypermonitorsFaces::PixelsPerCm(SizeCm)).RoundToVector();
        Display->SetDrawSize(Pixels);
        Set(*Display);
        Display->Faces = MakeShared<FHypermonitorsFaces>();
        Save(bHandheld ? Display->HandheldFace() : Display->ScreenFace(), Name, Pixels, 1.f);
    };
    FHypermonitorsScreenSettings Look;
    Look.Title = TEXT("Steel works");
    Look.Network = SteelNet;
    Look.bTotals = true;
    Shoot(TEXT("screen-rows"), FVector2D(780, 380), [&](auto &D) { D.ShowScreen(Look, SteelRows, 12, 2, {}, FIntPoint(8, 4)); });
    FHypermonitorsScreenSettings Tiled;
    Tiled.Title = TEXT("Power and drones");
    Tiled.bAllNetworks = true;
    Tiled.Layout = EHypermonitorsLayout::Tiles;
    TArray<FHypermonitorsRow> TileRows = PowerRows;
    TileRows.Add(Drones);
    TileRows.Add(IngotStore);
    Shoot(TEXT("screen-tiles"), FVector2D(780, 380), [&](auto &D) { D.ShowScreen(Tiled, TileRows, 12, 2, {}, FIntPoint(8, 4)); });

    TArray<FHypermonitorsTile> Tiles;
    const auto Tile = [&](EHypermonitorsTile Kind, FIntRect At, const FString &Text, const FHypermonitorsRow *Of = nullptr, TOptional<EF> Own = {}) {
        FHypermonitorsTile &T = Tiles.AddDefaulted_GetRef();
        T.Kind = Kind;
        T.Text = Text;
        T.Id = Of ? Of->Id : 0;
        T.bOwnLook = Own.IsSet();
        T.Look = Own.Get(EF::Reading);
        HypermonitorsBoard::Set(T, At);
    };
    const auto Named = [&](const TCHAR *Name) { return All.FindByPredicate([Name](const auto &Each) { return Each.Name == Name; }); };
    using ET = EHypermonitorsTile;
    Tile(ET::Heading, FIntRect(0, 0, 8, 1), TEXT("Steel works"));
    Tile(ET::Heading, FIntRect(8, 0, 12, 1), TEXT("Power"));
    Tile(ET::Sensor, FIntRect(0, 1, 4, 3), FString(), &CoalFeed);
    Tile(ET::Sensor, FIntRect(4, 1, 8, 3), FString(), &IngotStore);
    Tile(ET::Sensor, FIntRect(8, 1, 12, 3), FString(), &MainGrid);
    Tile(ET::List, FIntRect(0, 3, 5, 6), SteelNet);
    Tile(ET::Totals, FIntRect(5, 3, 8, 6), SteelNet);
    Tile(ET::Sensor, FIntRect(8, 3, 10, 4), FString(), Named(TEXT("Fuel tank")));
    Tile(ET::Sensor, FIntRect(10, 3, 12, 4), FString(), Named(TEXT("Battery bank")));
    Tile(ET::Sensor, FIntRect(8, 4, 12, 6), FString(), &Gen, EF::Sign);
    FHypermonitorsScreenSettings Boarded;
    Boarded.Title = TEXT("Control room");
    Boarded.bAllNetworks = true;
    Boarded.Layout = EHypermonitorsLayout::Board;
    Shoot(TEXT("screen-board"), FVector2D(1580, 780), [&](auto &D) { D.ShowScreen(Boarded, All, 24, 3, Tiles, FIntPoint(12, 6)); });

    FHypermonitorsScreenSettings Mine;
    Mine.bAllNetworks = true;
    const TArray<FHypermonitorsRow> MyRows = {CoalFeed, IngotStore, MainGrid, *Named(TEXT("Fuel tank")), Drones};
    Shoot(TEXT("handheld-dashboard"), AHypermonitorsHandheld::DisplaySize, [&](auto &D) { D.ShowHandheld(Mine, MyRows, {}, AHypermonitorsHandheld::Grid, MyRows.Num(), 0, {}); }, true);
    FHypermonitorsScan Scan;
    Scan.Building = Box;
    Scan.bPinned = true;
    Scan.Row = Row(TEXT(""), FString(), Storage, Box, Plates, 3120, 4800, 120);
    All.Pop(EAllowShrinking::No); // or the references above go stale
    for (const auto &[Metric, Value, Max] : {TTuple<EM, float, float>(EM::Percent, 65.f, 100.f), TTuple<EM, float, float>(EM::Change, 120.f, 0.f)})
    {
        FHypermonitorsReading &More = Scan.More.Add_GetRef(Scan.Row.Reading);
        More.Metric = Metric;
        More.Value = Value;
        More.Max = Max;
    }
    Shoot(TEXT("handheld-scan"), AHypermonitorsHandheld::DisplaySize, [&](auto &D) { D.ShowHandheld(Mine, MyRows, {}, AHypermonitorsHandheld::Grid, MyRows.Num(), 0, Scan); }, true);

    for (const auto &[Face, Name] : {TPair<EF, const TCHAR *>(EF::Reading, TEXT("look-reading")), TPair<EF, const TCHAR *>(EF::Graph, TEXT("look-graph")), TPair<EF, const TCHAR *>(EF::Sign, TEXT("look-sign"))})
    {
        FHypermonitorsRow Shown = Gen;
        Shown.Face = Face;
        FHypermonitorsFaces Faces;
        Save(Faces.Sensor(Shown), Name, FVector2D(1120, 560), 2.f);
    }

    // Windows. Their lists and graphs come from the server, so here they are put in by hand.
    const auto Window = [&]<typename T>(const TCHAR *Name, UObject *On, float Scale, T *, const TFunction<void(T &)> &Fill, const TFunction<bool(const FString &)> &IsNetwork) {
        TStrongObjectPtr<T> W(NewObject<T>(World));
        W->Initialize();
        W->mInteractObject = On;
        const TSharedRef<SWidget> Slate = W->TakeWidget();
        Fill(*W);
        // FillNetworks takes the names from the server's list.
        if (W->Networks)
        {
            W->Networks->ClearChildren();
            for (const FString &Each : {FString(), PowerNet, SteelNet})
                W->Networks->AddSlot().Padding(0, 0, 6, 6)[HypermonitorsUi::Action(HypermonitorsText::NetworkName(Each), [] { return FReply::Handled(); }, [IsNetwork, Each] { return IsNetwork(Each); })];
        }
        Save(Slate, FString(Name), FVector2D(1500, 1300), 1.f); // to learn how high it is; overwritten below
        const FVector2D Wanted = Slate->GetDesiredSize();
        Save(Slate, Name, (Wanted * Scale).RoundToVector(), Scale, FMath::CeilToInt32(24 * Scale));
        World->GetTimerManager().ClearAllTimersForObject(W.Get());
    };
    const auto Items = [](const TArray<FHypermonitorsRow> &Of) {
        TArray<TSharedPtr<FHypermonitorsRow>> Shared;
        for (const FHypermonitorsRow &Each : Of)
            Shared.Add(MakeShared<FHypermonitorsRow>(Each));
        return Shared;
    };
    const auto SensorWindow = [&](const TCHAR *Name, const FHypermonitorsRow &Of, float Below, const TArray<float> &History) {
        auto *Monitor = GetMutableDefault<AHypermonitorsMonitor>();
        Monitor->Reading = Of.Reading;
        Monitor->Settings.Name = Of.Name;
        Monitor->Settings.Network = Of.Network;
        Monitor->Settings.Metric = Of.Reading.Metric;
        Monitor->Settings.Face = Of.Face;
        Monitor->Settings.AlarmBelow = Below;
        Window(Name, Monitor, 1.5f, (UHypermonitorsSensorWindow *)nullptr, TFunction<void(UHypermonitorsSensorWindow &)>([&](auto &W) { W.Graph->Show(History, Below, -1.f); }),
               [&](const FString &Each) { return Each == Of.Network; });
    };
    SensorWindow(TEXT("ui-monitor"), CoalFeed, 150.f, CoalFeed.History);
    FHypermonitorsRow Draining = IngotStore;
    Draining.Reading.Metric = EM::Change;
    Draining.Reading.Value = -54.f;
    Draining.Reading.Max = 0.f;
    Draining.Reading.Alarm = EA::Low;
    SensorWindow(TEXT("ui-monitor-drain"), Draining, 0.f, Past(42, -54, 5));

    const auto SetScreen = [](AHypermonitorsScreen &Screen, const FHypermonitorsScreenSettings &Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &On, const TArray<FHypermonitorsRow> &Rows) {
        Screen.Settings = Settings;
        Screen.PickedIds = Picked;
        Screen.Tiles = On;
        Screen.Rows = Rows;
    };
    using FScreenFill = TFunction<void(UHypermonitorsScreenWindow &)>;
    auto *Large = GetMutableDefault<AHypermonitorsLargeScreen>();
    SetScreen(*Large, Look, {}, {}, SteelRows);
    const auto List = [&](auto &W) {
        W.All = Items(All);
        W.bListed = true;
        W.OnListed(true);
    };
    Window(TEXT("ui-screen"), Large, 1.5f, (UHypermonitorsScreenWindow *)nullptr, FScreenFill(List), [&](const FString &Each) { return Each == SteelNet; });
    SetScreen(*Large, Look, {CoalFeed.Id, IngotStore.Id, All[3].Id}, {}, SteelRows);
    Window(TEXT("ui-screen-picked"), Large, 1.5f, (UHypermonitorsScreenWindow *)nullptr, FScreenFill(List), [&](const FString &Each) { return Each == SteelNet; });
    auto *Huge = GetMutableDefault<AHypermonitorsHugeScreen>();
    SetScreen(*Huge, Boarded, {}, Tiles, All);
    Window(TEXT("ui-board"), Huge, 1.2f, (UHypermonitorsScreenWindow *)nullptr, FScreenFill([&](UHypermonitorsScreenWindow &W) {
        List(W);
        W.Board->Select(3); // the ingot store
    }), [](const FString &) { return false; });

    auto *Handheld = GetMutableDefault<AHypermonitorsHandheld>();
    Handheld->PinnedIds = {CoalFeed.Id, IngotStore.Id, MainGrid.Id, Named(TEXT("Fuel tank"))->Id, Drones.Id};
    Window(TEXT("ui-handheld"), Handheld, 1.25f, (UHypermonitorsHandheldWindow *)nullptr, TFunction<void(UHypermonitorsHandheldWindow &)>([&](UHypermonitorsHandheldWindow &W) {
        W.bPinnedOnly = false;
        List(W);
        W.OnHistoryOf(CoalFeed.Id, CoalFeed.History, 150.f, -1.f);
    }), [](const FString &) { return false; });
    return true;
}
#endif
