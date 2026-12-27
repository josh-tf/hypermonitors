// The live faces of monitors and screens. Each is a texture that is redrawn only when its numbers change, is on screen and has the
// player near and in front of it.
#include "HypermonitorsDisplay.h"
#include "Buildables/FGBuildable.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FGInputLibrary.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HypermonitorsFaces.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Widgets/Layout/SDPIScaler.h"

namespace
{
constexpr double DisplayPageSeconds = 8.;
constexpr float DisplayCheckSeconds = .5f;
constexpr int32 TotalLines = 3, HandheldRows = 5;

float NaturalHeight(const TSharedRef<SWidget> &Widget)
{
    Widget->SlatePrepass(1.f);
    return Widget->GetDesiredSize().Y;
}
} // namespace

UHypermonitorsDisplay::UHypermonitorsDisplay(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
    // As the game's own belt monitor: no tick but the one that draws a requested change.
    bManuallyRedraw = true;
    TickMode = ETickMode::Disabled;
    BlendMode = EWidgetBlendMode::Opaque;
    CastShadow = false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
}

UHypermonitorsDisplay *UHypermonitorsDisplay::Make(AActor *On, const FVector &At, float Yaw, const FVector2D &SizeCm, float InRange)
{
    UWorld *World = On ? On->GetWorld() : nullptr;
    if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || !On->GetRootComponent())
        return nullptr;
    const double Pixels = FHypermonitorsFaces::PixelsPerCm(SizeCm);
    auto *Display = NewObject<UHypermonitorsDisplay>(On, NAME_None, RF_Transient);
    Display->SetupAttachment(On->GetRootComponent());
    // A widget component's front is +X.
    Display->SetRelativeLocationAndRotation(At, FRotator(0., Yaw + 90., 0.));
    Display->SetRelativeScale3D(FVector(1. / Pixels));
    Display->SetDrawSize(SizeCm * Pixels);
    Display->Range = InRange;
    // Registered once the player is near. The random start spreads a factory's displays over the frames.
    World->GetTimerManager().SetTimer(Display->Timer, Display, &UHypermonitorsDisplay::Check, DisplayCheckSeconds, true, FMath::FRandRange(.01f, DisplayCheckSeconds));
    return Display;
}

void UHypermonitorsDisplay::ShowSensor(const FString &Name, const FHypermonitorsReading &Reading, EHypermonitorsFace Style, const TArray<float> &History, const FHypermonitorsSensorSettings &Alarms)
{
    bScreen = false;
    Sensor.Name = Name;
    Sensor.Reading = Reading;
    Sensor.Face = Style;
    Sensor.History = History;
    Below = Alarms.AlarmBelow;
    Above = Alarms.AlarmAbove;
    Redraw();
}

void UHypermonitorsDisplay::ShowScreen(const FHypermonitorsScreenSettings &InSettings, const TArray<FHypermonitorsRow> &InRows, int32 InRowsPerColumn, int32 InColumns,
                                       const TArray<FHypermonitorsTile> &InTiles, const FIntPoint &InGrid, int32 InLeftOut)
{
    bScreen = true;
    Settings = InSettings;
    Rows = InRows;
    RowsPerColumn = InRowsPerColumn;
    Columns = InColumns;
    Tiles = InTiles;
    Grid = InGrid;
    LeftOut = InLeftOut;
    Redraw();
}

void UHypermonitorsDisplay::ShowHandheld(const FHypermonitorsScreenSettings &InSettings, const TArray<FHypermonitorsRow> &InRows, const TArray<FHypermonitorsTile> &InTiles, const FIntPoint &InGrid,
                                         int32 InPinned, int32 InLeftOut, const FHypermonitorsScan &InScan)
{
    bScreen = bHandheld = true;
    Settings = InSettings;
    Rows = InRows;
    Tiles = InTiles;
    Grid = InGrid;
    Pinned = InPinned;
    LeftOut = InLeftOut;
    if (Scan.Building != InScan.Building) // from the first page, there and back
    {
        Page = 0;
        PageAt = GetWorld()->GetTimeSeconds();
    }
    Scan = InScan;
    Redraw();
}

void UHypermonitorsDisplay::Redraw()
{
    bDirty = true;
    if (bNear)
        RequestRenderUpdate();
}

void UHypermonitorsDisplay::Check()
{
    const AActor *On = GetOwner();
    const UWorld *World = On ? On->GetWorld() : nullptr;
    if (!World || !On->HasActorBegunPlay()) // not begun, or being removed
        return;
    const APlayerController *Player = GEngine->GetFirstLocalPlayerController(World);
    if (!Player)
        return;
    FVector Eye;
    FRotator Look;
    Player->GetPlayerViewPoint(Eye, Look);
    // From the owner: an unregistered component has no world transform of its own.
    const FTransform &Root = On->GetActorTransform();
    const FVector To = Eye - Root.TransformPosition(GetRelativeLocation());
    const double InFront = To | Root.TransformVectorNoScale(GetRelativeRotation().Vector());
    // A little slack once shown, so standing on the edge doesn't switch it on and off.
    const bool bNow = !On->IsHidden() && To.SizeSquared() < FMath::Square(bNear ? Range * 1.1 : double(Range)) && InFront > (bNear ? -100. : 0.);
    if (bNow != bNear)
        SetNear(bNow);
    else if (bNear && Faces && Faces->bIconsLoading && IconRedraws > 0)
    {
        --IconRedraws; // not for ever: texture memory can be full
        Redraw();
    }
    else if (bNear && bScreen && Pages > 1 && World->GetTimeSeconds() - PageAt >= DisplayPageSeconds)
    {
        ++Page; // the faces wrap it
        PageAt = World->GetTimeSeconds();
        Redraw();
    }
}

void UHypermonitorsDisplay::SetNear(bool bNow)
{
    bNear = bNow;
    if (bNear)
    {
        Page = 0;
        IconRedraws = 10;
        PageAt = GetOwner()->GetWorld()->GetTimeSeconds();
        if (!Content)
            Content = SNew(SBox);
        RegisterComponent();
        SetSlateWidget(Content);
        Redraw();
        return;
    }
    UnregisterComponent();
    ReleaseResources();
    if (RenderTarget)
        RenderTarget->ReleaseResource(); // now, not at some later garbage collection
    RenderTarget = nullptr;
    MaterialInstance = nullptr;
    Content->SetContent(SNullWidget::NullWidget);
    Faces.Reset();
}

void UHypermonitorsDisplay::DrawWidgetToRenderTarget(float DeltaTime)
{
    // Only here, so a face nobody looks at costs nothing however often its numbers change.
    if (bDirty && Content)
    {
        bDirty = false;
        const TSharedPtr<FHypermonitorsFaces> Old = MoveTemp(Faces); // the old face points at its brushes until it is replaced
        Faces = MakeShared<FHypermonitorsFaces>();
        Pages = 1;
        Content->SetContent(bHandheld ? HandheldFace() : bScreen ? ScreenFace() : Faces->Sensor(Sensor, 1., Below, Above));
    }
    Super::DrawWidgetToRenderTarget(DeltaTime);
    if (RenderTarget)
        RenderTarget->UpdateResourceImmediate(false); // makes its mips
}

void UHypermonitorsDisplay::UpdateRenderTarget(FIntPoint DesiredRenderTargetSize)
{
    // The engine's target has no mips, so small text shimmers from a few metres on. Ours, still without a size, gets it from Super.
    const bool bNew = !RenderTarget;
    if (bNew)
    {
        RenderTarget = NewObject<UTextureRenderTarget2D>(this);
        RenderTarget->bAutoGenerateMips = true;
        RenderTarget->Filter = TF_Trilinear;
        RenderTarget->ClearColor = FLinearColor::Transparent; // differs from the one it needs, so Super passes that on to the material
    }
    Super::UpdateRenderTarget(DesiredRenderTargetSize);
    if (bNew)
        UpdateMaterialInstanceParameters();
}

TSharedRef<SWidget> UHypermonitorsDisplay::ScreenFace()
{
    using namespace HypermonitorsUi;
    const FText Network = Settings.bAllNetworks ? AllNetworks() : HypermonitorsText::NetworkName(Settings.Network);
    int32 Alarms = 0;
    for (const FHypermonitorsRow &Row : Rows)
        Alarms += Row.Reading.Alarm != EHypermonitorsAlarm::None;

    const auto Title = SNew(SHorizontalBox);
    Title->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Line(Settings.Title.IsEmpty() ? Network : FText::FromString(Settings.Title), 36, TextPrimary, true)];
    // Alarms may be on another page.
    if (Alarms)
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)
            [Surface(Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiAlarms", "{0} in alarm"), Alarms), 25, FLinearColor::White, true), FSlateColor(Red), FMargin(14, 2))];
    if (!Settings.Title.IsEmpty())
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)[Line(Network, 25, TextMuted)];
    if (LeftOut > 0) // more than a screen is sent
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiMoreTotals", "+{0} more"), LeftOut), 25, Amber, true)];
    const auto Lines = SNew(SVerticalBox);
    const TSharedRef<SWidget> Top = Surface(Title, FSlateColor(Hex(TEXT("2B2E33"))), FMargin(18, 6));
    const FVector2D Size = GetDrawSize();
    const bool bBoard = Settings.Layout == EHypermonitorsLayout::Board, bTitle = FHypermonitorsFaces::HasTitle(Size);
    if (bTitle) // on a Board always as high, so that the editor can show the same
        Lines->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(bBoard ? FOptionalSize(FHypermonitorsFaces::TitleHeight) : FOptionalSize())[Top]];
    if (bTitle)
        Lines->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(5)[Surface(SNullWidget::NullWidget, FSlateColor(Alarms ? Red : Orange), FMargin(0))]];

    if (bBoard && Tiles.Num())
    {
        Lines->AddSlot().FillHeight(1)[Faces->Board(Tiles, Rows, Grid, FHypermonitorsFaces::BoardArea(Size), Settings.bAlarmsFirst, Page, Pages)];
        return Surface(Lines, FSlateColor(Face), FMargin(0));
    }
    if (Rows.IsEmpty() || bBoard)
    {
        const FText Empty = bBoard                          ? NSLOCTEXT("Hypermonitors", "UiEmptyBoard", "Nothing on this board yet. Use this screen to lay it out.")
                            : Settings.bAllNetworks         ? NSLOCTEXT("Hypermonitors", "UiEmptyAll", "No sensors yet. Build a sensor on a belt, pipe or machine and it shows up here.")
                            : Settings.Network.IsEmpty() ? NSLOCTEXT("Hypermonitors", "UiEmptyMain", "No sensors on this network yet. Build a sensor on a belt, pipe or machine and it shows up here.")
                                                         : FText::Format(NSLOCTEXT("Hypermonitors", "UiEmpty", "No sensors on this network yet. Build a sensor and set its network to {0}."), Network);
        Lines->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock).Text(Empty).Font(Font(bTitle ? 32 : 24)).ColorAndOpacity(TextMuted).Justification(ETextJustify::Center).WrapTextAt(float(Size.X) * .8f)];
        return Surface(Lines, FSlateColor(Face), FMargin(0));
    }

    const TArray<FHypermonitorsRow> Totals = Settings.bTotals && bTitle ? HypermonitorsText::Totals(Rows) : TArray<FHypermonitorsRow>();
    TSharedRef<SWidget> Bottom = SNullWidget::NullWidget;
    if (Totals.Num())
    {
        // Two a column; the last place says how many didn't fit.
        const int32 PerLine = 2 * Columns, Most = TotalLines * PerLine;
        const auto Block = SNew(SVerticalBox);
        Block->AddSlot().AutoHeight()[Line(NSLOCTEXT("Hypermonitors", "UiTotals", "TOTALS"), 19, Orange, true)];
        for (int32 First = 0; First < FMath::Min(Totals.Num(), Most); First += PerLine)
        {
            const auto Across = SNew(SHorizontalBox);
            for (int32 At = First; At < First + PerLine; ++At)
            {
                TSharedRef<SWidget> Cell = SNullWidget::NullWidget;
                if (At == Most - 1 && Totals.Num() > Most)
                    Cell = Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiMoreTotals", "+{0} more"), Totals.Num() - At), 22, TextMuted);
                else if (Totals.IsValidIndex(At))
                    Cell = Faces->Total(Totals[At]);
                Across->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(At > First ? 28 : 0, 0, 0, 0)[Cell];
            }
            Block->AddSlot().AutoHeight()[Across];
        }
        Bottom = Surface(Block, FSlateColor(Hex(TEXT("1D2024"))), FMargin(18, 4, 18, 8));
    }

    // Names decide how wide a row has to be; numbers don't, or its size would jump with them.
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    double NameWidth = 0.;
    for (const FHypermonitorsRow &Row : Rows)
        NameWidth = FMath::Max(NameWidth, double(Measure->Measure(HypermonitorsText::Name(Row.Name, Row.Reading), Font(25)).X));
    const double Height = Size.Y - (bTitle ? NaturalHeight(Top) + 5. : 0.) - 16.;
    const FPage Fit = FitPage(Settings.Layout, Rows.Num(), FVector2D(Size.X - 24., Height - NaturalHeight(Bottom)), FVector2D(FMath::Clamp(560. + NameWidth, 620., 900.), Height / RowsPerColumn));
    Pages = FMath::Max(1, FMath::DivideAndRoundUp(Rows.Num(), Fit.Rows * Fit.Columns));
    Page %= Pages;
    if (Pages > 1)
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(20, 0, 0, 0)
            [Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiPage", "{0}/{1}"), Page + 1, Pages), 28, TextPrimary, true)];

    Lines->AddSlot().FillHeight(1).Padding(12, 10, 12, 6)[FHypermonitorsFaces::Table(Fit, Page, [&](int32 At, int32 Slot) -> TSharedRef<SWidget> {
        return !Rows.IsValidIndex(At) ? SNullWidget::NullWidget : Fit.bTiles ? Faces->Sensor(Rows[At], Fit.Scale) : Faces->RowLine(Rows[At], Slot % 2 == 1, Fit.Scale, Settings.bAllNetworks);
    })];
    Lines->AddSlot().AutoHeight()[Bottom];
    return Surface(Lines, FSlateColor(Face), FMargin(0));
}

TSharedRef<SWidget> UHypermonitorsDisplay::ScanFace()
{
    using namespace HypermonitorsUi;
    const auto Says = [](const FText &What) {
        return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Line(What, 38, TextMuted)];
    };
    if (Scan.bMeasuring)
        return Says(NSLOCTEXT("Hypermonitors", "UiMeasuring", "Measuring..."));
    if (Scan.Row.Reading.Kind == EHypermonitorsKind::None)
        return Says(NSLOCTEXT("Hypermonitors", "UiScanNothing", "Nothing to read here."));
    const FVector2D &Area = FHypermonitorsFaces::HandheldArea;
    constexpr double LineHeight = 48.;
    const double Height = Area.Y - LineHeight * Scan.More.Num() - 16., Scale = FMath::Min((Area.X - 16.) / 560., Height / 280.); // an Inline Monitor's face
    const auto Lines = SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1).Padding(8)[SNew(SDPIScaler).DPIScale(float(Scale))[Faces->Sensor(Scan.Row, Scale)]];
    for (const FHypermonitorsReading &Each : Scan.More)
        Lines->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(float(LineHeight)).Padding(FMargin(26, 0))
            [SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Metric(Each), 30, TextMuted)] +
             SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(HypermonitorsText::Amount(Each, Each.Value), 32, FLinearColor::White, true)]]];
    return Lines;
}

TSharedRef<SWidget> UHypermonitorsDisplay::HandheldFace()
{
    using namespace HypermonitorsUi;
    const bool bScan = Scan.Building != nullptr, bOne = bScan && !Scan.bScreen, bBoard = !bScan && Settings.Layout == EHypermonitorsLayout::Board;
    const TArray<FHypermonitorsRow> &Shown = bScan ? Scan.Listed : Rows;
    const FHypermonitorsScreenSettings &Of = bScan ? Scan.Screen : Settings;
    int32 Alarms = 0;
    for (const FHypermonitorsRow &Row : Shown)
        Alarms += Row.Reading.Alarm != EHypermonitorsAlarm::None;
    const FVector2D &Area = FHypermonitorsFaces::HandheldArea;

    // Few and big, unless the player asks for more.
    FPage Fit{1, HandheldRows, 1., false};
    if (!bScan && Settings.Layout == EHypermonitorsLayout::TwoColumns)
        Fit = {2, 7, .74, false};
    else if (!bScan && Settings.Layout == EHypermonitorsLayout::Tiles)
        Fit = FitPage(Settings.Layout, Shown.Num(), Area - FVector2D(16., 8.), Area);
    TSharedRef<SWidget> Body = SNullWidget::NullWidget;
    if (bOne)
        Body = ScanFace();
    else if (bBoard && Tiles.Num())
        Body = Faces->Board(Tiles, Rows, Grid, Area, Settings.bAlarmsFirst, Page, Pages);
    else if (Shown.IsEmpty() || bBoard)
        Body = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock)
                 .Text(bBoard ? NSLOCTEXT("Hypermonitors", "UiEmptyDashboard", "Nothing on your board yet. Scan something and pin it, or open the panel to lay it out.")
                              : NSLOCTEXT("Hypermonitors", "UiEmptyAll", "No sensors yet. Build a sensor on a belt, pipe or machine and it shows up here."))
                 .Font(Font(34)).ColorAndOpacity(TextMuted).Justification(ETextJustify::Center).WrapTextAt(float(Area.X) * .85f)];
    else
    {
        Pages = FMath::Max(1, FMath::DivideAndRoundUp(Shown.Num(), Fit.Rows * Fit.Columns));
        Page %= Pages;
        Body = SNew(SBox).Padding(FMargin(8, 6, 8, 2))[FHypermonitorsFaces::Table(Fit, Page, [&](int32 At, int32 Slot) -> TSharedRef<SWidget> {
            return !Shown.IsValidIndex(At) ? SNullWidget::NullWidget : Fit.bTiles ? Faces->Sensor(Shown[At], Fit.Scale) : Faces->HandheldRow(Shown[At], Slot % 2 == 1);
        })];
    }

    const auto *Building = Scan.Building ? Scan.Building->GetDefaultObject<AFGBuildable>() : nullptr;
    const FText Name = !Of.Title.IsEmpty()     ? FText::FromString(Of.Title)
                       : bScan                 ? (Building ? Building->mDisplayName : FText::GetEmpty())
                       : bBoard                ? NSLOCTEXT("Hypermonitors", "UiDashboard", "Dashboard")
                       : Pinned                ? NSLOCTEXT("Hypermonitors", "UiPinned", "Pinned")
                       : Settings.bAllNetworks ? NSLOCTEXT("Hypermonitors", "UiAllSensors", "All sensors")
                                               : HypermonitorsText::NetworkName(Settings.Network);
    const auto Title = SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [Line(bScan ? FText::Format(NSLOCTEXT("Hypermonitors", "UiScan", "Scan: {0}"), Name) : Name, 32, TextPrimary, true)];
    const auto Tag = [&Title](const TSharedRef<SWidget> &What) { Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[What]; };
    if (Alarms)
        Tag(Surface(Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiAlarms", "{0} in alarm"), Alarms), 26, FLinearColor::White, true), FSlateColor(Red), FMargin(12, 0)));
    if (bScan && Scan.bFull)
        Tag(Line(NSLOCTEXT("Hypermonitors", "UiPinFull", "No room to pin"), 26, Amber, true));
    else if (bScan && Scan.bPinned)
        Tag(Surface(Line(NSLOCTEXT("Hypermonitors", "UiPinned", "Pinned"), 26, FLinearColor::White, true), FSlateColor(ButtonOrange), FMargin(12, 0)));
    if (!bScan && LeftOut > 0)
        Tag(Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiMoreTotals", "+{0} more"), LeftOut), 26, Amber, true));
    if (!bOne && !bBoard && Pages > 1) // a Board's lists say it themselves
        Tag(Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiPage", "{0}/{1}"), Page + 1, Pages), 28, TextPrimary, true));
    const auto Lines = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(58)[Surface(Title, FSlateColor(Hex(TEXT("2B2E33"))), FMargin(18, 0))]] +
                       SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(4)[Surface(SNullWidget::NullWidget, FSlateColor(Alarms ? Red : bScan ? Green : Orange), FMargin(0))]] +
                       SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(float(Area.Y))[Body]];

    // The keys, as the player has them. Only whoever holds it can press them.
    APlayerController *Player = GEngine->GetFirstLocalPlayerController(GetOwner()->GetWorld());
    if (Player && GetOwner()->GetInstigator() == Player->GetPawn())
    {
        const auto Key = [Player](const TCHAR *Action, const TCHAR *Usual) {
            const FText Known = UFGInputLibrary::GetInputActionNameAsText(Player, FName(Action));
            return Known.IsEmpty() ? FText::FromString(Usual) : Known;
        };
        Lines->AddSlot().FillHeight(1).VAlign(VAlign_Center).Padding(18, 0)[Line(
            FText::Format(NSLOCTEXT("Hypermonitors", "UiHandheldKeys", "{0}: scan   {1}: pin   {2}: dashboard"), Key(TEXT("PlayerActions_PrimaryFire"), TEXT("LMB")), Key(TEXT("PlayerActions_Reload"), TEXT("R")),
                          Key(TEXT("PlayerActions_SecondaryFire"), TEXT("RMB"))),
            23, TextMuted)];
    }
    return Surface(Lines, FSlateColor(Face), FMargin(0));
}
