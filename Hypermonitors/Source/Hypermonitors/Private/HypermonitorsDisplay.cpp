// The live faces of monitors and screens. Each is a texture that is redrawn only when its numbers change, is on screen and has the
// player near and in front of it.
#include "HypermonitorsDisplay.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HypermonitorsGraph.h"
#include "HypermonitorsStyle.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Resources/FGItemDescriptor.h"
#include "TimerManager.h"
#include "Widgets/Layout/SDPIScaler.h"

namespace
{
constexpr double DisplayPageSeconds = 8.;
constexpr float DisplayCheckSeconds = .5f;
// Pixels per cm: a monitor (140 cm wide) is read from nearer than a screen, and a large screen's texture is already 2000 x 1000.
constexpr float MonitorPixels = 4.f, ScreenPixels = 2.5f;
constexpr int32 TotalLines = 3;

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
    const float Pixels = SizeCm.X <= 200. ? MonitorPixels : ScreenPixels;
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

void UHypermonitorsDisplay::ShowScreen(const FHypermonitorsScreenSettings &InSettings, const TArray<FHypermonitorsRow> &InRows, int32 InRowsPerColumn, int32 InColumns)
{
    bScreen = true;
    Settings = InSettings;
    Rows = InRows;
    RowsPerColumn = InRowsPerColumn;
    Columns = InColumns;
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
    else if (bNear && bIconsLoading && IconRedraws > 0)
    {
        --IconRedraws; // not for ever: texture memory can be full
        bIconsLoading = false;
        Redraw();
    }
    else if (bNear && bScreen && PageCount() > 1 && World->GetTimeSeconds() - PageAt >= DisplayPageSeconds)
    {
        ++Page; // ScreenFace wraps it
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
    Icons.Reset();
    Brushes.Reset();
}

void UHypermonitorsDisplay::DrawWidgetToRenderTarget(float DeltaTime)
{
    // Only here, so a face nobody looks at costs nothing however often its numbers change.
    if (bDirty && Content)
    {
        bDirty = false;
        const TArray<TSharedPtr<FSlateBrush>> Old = MoveTemp(Brushes); // the old face points at them until it is replaced
        Brushes.Reset();
        Icons.Reset();
        Content->SetContent(bScreen ? ScreenFace() : SensorFace(Sensor));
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

TSharedRef<SWidget> UHypermonitorsDisplay::Icon(const FHypermonitorsReading &Of, float Size, double Scale)
{
    UTexture2D *Texture = nullptr;
    if (Of.Item)
    {
        // The small icon is 64 px.
        Texture = Size * Scale > 64. ? UFGItemDescriptor::GetBigIcon(Of.Item) : UFGItemDescriptor::GetSmallIcon(Of.Item);
        Texture = Texture ? Texture : UFGItemDescriptor::GetSmallIcon(Of.Item);
    }
    const auto Holder = SNew(SBox).WidthOverride(Size).HeightOverride(Size);
    if (Texture)
    {
        Icons.Add(Texture);
        if (!Texture->IsFullyStreamedIn())
        {
            Texture->SetForceMipLevelsToBeResident(10.f);
            bIconsLoading = true;
        }
        const TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateImageBrush>(Texture, FVector2D(Size, Size));
        Brushes.Add(Brush);
        Holder->SetContent(SNew(SImage).Image(Brush.Get()));
    }
    return Holder;
}

TSharedRef<SWidget> UHypermonitorsDisplay::SensorFace(const FHypermonitorsRow &Row, double Scale)
{
    using namespace HypermonitorsUi;
    const FHypermonitorsReading &InReading = Row.Reading;
    // A graph needs its history: a screen sends only so many.
    const bool bGraph = Row.Face == EHypermonitorsFace::Graph && Row.History.Num() >= 2, bSign = Row.Face == EHypermonitorsFace::Sign;
    const bool bAlarm = InReading.Alarm != EHypermonitorsAlarm::None;
    const float Share = InReading.Share();
    const auto Lines = SNew(SVerticalBox);
    const auto Top = SNew(SHorizontalBox);
    Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Name(Row.Name, InReading), 27, TextPrimary, true)];
    if (bAlarm)
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Surface(Line(AlarmText(InReading), 24, FLinearColor::White, true), FSlateColor(Red), FMargin(12, 0))];
    Lines->AddSlot().AutoHeight()[Top];
    if (InReading.Kind == EHypermonitorsKind::None)
    {
        Lines->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Line(HypermonitorsText::Status(InReading), 44, TextMuted, true)];
        return Surface(Surface(Lines, FSlateColor(Face), FMargin(18, 10)), FSlateColor(Track), FMargin(6));
    }
    FText Number, Unit;
    Headline(InReading, Number, Unit);
    if (bGraph)
    {
        // What it is and how much on one line, the rest for the line itself.
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) +
                                      SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Metric(InReading), 22, TextMuted)] +
                                      SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[Line(HypermonitorsText::Amount(InReading, InReading.Value), 36, FLinearColor::White, true)]];
        const FHypermonitorsReading Plain = Unitless(InReading); // the unit is above, and would not fit twice
        const auto Graph = SNew(SHypermonitorsGraph).Thick(5.f);
        Graph->Show(Row.History, bScreen ? -1.f : Below, bScreen ? -1.f : Above);
        Lines->AddSlot().FillHeight(1).Padding(0, 6)[Surface(Graph, FSlateColor(Well), FMargin(6))];
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) +
                                      SHorizontalBox::Slot().FillWidth(1)[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiLowest", "Lowest: {0}"), HypermonitorsText::Amount(Plain, FMath::Min(Row.History))), 20, TextMuted)] +
                                      SHorizontalBox::Slot().AutoWidth()[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiHighest", "Highest: {0}"), HypermonitorsText::Amount(Plain, FMath::Max(Row.History))), 20, TextMuted)]];
        return Surface(Surface(Lines, FSlateColor(bAlarm ? FaceAlarm : Face), FMargin(18, 8)), FSlateColor(bAlarm ? Red : Track), FMargin(bAlarm ? 10 : 6));
    }
    const auto Middle = SNew(SHorizontalBox);
    if (InReading.Item)
        Middle->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)[Icon(InReading, 96, Scale)];
    Middle->AddSlot().FillWidth(1)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)
        [SNew(SHorizontalBox) +
         SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(STextBlock).Text(Number).Font(Font(bSign ? 150 : 84, true)).ColorAndOpacity(FLinearColor::White)] +
         SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(14, 0, 0, bSign ? 28 : 16)[SNew(STextBlock).Text(Unit).Font(Font(bSign ? 50 : 34)).ColorAndOpacity(TextMuted)]]];
    Lines->AddSlot().FillHeight(1)[Middle];
    if (Share >= 0.f && !bSign)
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Bar(Share, BarColor(InReading), 22)] +
                                      SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[Line(FText::AsPercent(Share), 27, TextPrimary, true)]];
    if (!bSign || InReading.Metric != EHypermonitorsMetric::Main) // a sign says only what its number is, where that isn't the usual
        Lines->AddSlot().AutoHeight()[Line(bSign ? HypermonitorsText::Metric(InReading) : HypermonitorsText::Detail(InReading), 23, TextMuted)];
    return Surface(Surface(Lines, FSlateColor(bAlarm ? FaceAlarm : Face), FMargin(18, 8)), FSlateColor(bAlarm ? Red : Track), FMargin(bAlarm ? 10 : 6));
}

TSharedRef<SWidget> UHypermonitorsDisplay::RowFace(const FHypermonitorsRow &Row, bool bShaded, double Scale)
{
    using namespace HypermonitorsUi;
    // Bigger than half its side: a round dot.
    static const FSlateRoundedBoxBrush Dot(FLinearColor::White, 10.f);
    const FHypermonitorsReading &Of = Row.Reading;
    const bool bAlarm = Of.Alarm != EHypermonitorsAlarm::None, bNothing = Of.Kind == EHypermonitorsKind::None;
    const float Share = Of.Share();
    // Over the bar: what matters most about the reading.
    const FText Note = bAlarm                                                                                        ? AlarmText(Of)
                       : Of.Status == EHypermonitorsStatus::None || Of.Status == EHypermonitorsStatus::Running ? (Share >= 0.f ? FText::AsPercent(Share) : FText::GetEmpty())
                                                                                                               : HypermonitorsText::Status(Of);
    const auto Last = SNew(SVerticalBox);
    Last->AddSlot().AutoHeight().HAlign(HAlign_Right)[Line(Note, 18, bAlarm ? FLinearColor::White : TextPrimary, bAlarm)];
    if (Share >= 0.f)
        Last->AddSlot().AutoHeight()[Bar(Share, BarColor(Of), 9)];
    return Surface(SNew(SHorizontalBox) +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SImage).Image(&Dot).ColorAndOpacity(StatusColor(Of)).DesiredSizeOverride(FVector2D(20, 20))] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0)[Icon(Of, 42, Scale)] +
                       SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Name(Row.Name, Of), 25)] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 16, 0)
                           [Line(bNothing ? HypermonitorsText::Status(Of) : HypermonitorsText::Value(Of), bNothing ? 22 : 27,
                                 bNothing ? TextMuted : FLinearColor::White, !bNothing)] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(136)[Last]],
                   FSlateColor(bAlarm ? Hex(TEXT("7A1E15")) : bShaded ? Hex(TEXT("23262A")) : Hex(TEXT("17191C"))), FMargin(12, 0));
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
    const auto Lines = SNew(SVerticalBox);
    const TSharedRef<SWidget> Top = Surface(Title, FSlateColor(Hex(TEXT("2B2E33"))), FMargin(18, 6));
    Lines->AddSlot().AutoHeight()[Top];
    Lines->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(5)[Surface(SNullWidget::NullWidget, FSlateColor(Alarms ? Red : Orange), FMargin(0))]];

    if (Rows.IsEmpty())
    {
        const FText Empty = Settings.bAllNetworks         ? NSLOCTEXT("Hypermonitors", "UiEmptyAll", "No sensors yet. Build a sensor on a belt, pipe or machine and it shows up here.")
                            : Settings.Network.IsEmpty() ? NSLOCTEXT("Hypermonitors", "UiEmptyMain", "No sensors on this network yet. Build a sensor on a belt, pipe or machine and it shows up here.")
                                                         : FText::Format(NSLOCTEXT("Hypermonitors", "UiEmpty", "No sensors on this network yet. Build a sensor and set its network to {0}."), Network);
        Lines->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock).Text(Empty).Font(Font(32)).ColorAndOpacity(TextMuted).Justification(ETextJustify::Center).WrapTextAt(float(GetDrawSize().X) * .8f)];
        return Surface(Lines, FSlateColor(Face), FMargin(0));
    }

    const TArray<FHypermonitorsRow> Totals = Settings.bTotals ? HypermonitorsText::Totals(Rows) : TArray<FHypermonitorsRow>();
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
                    Cell = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[Icon(Totals[At].Reading, 34)] +
                           SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Name(Totals[At].Name, Totals[At].Reading), 22)] +
                           SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[Line(HypermonitorsText::Value(Totals[At].Reading), 23, FLinearColor::White, true)];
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
    const FVector2D Face2D = GetDrawSize();
    const double Height = Face2D.Y - NaturalHeight(Top) - 5. - 16.;
    const FPage Fit = FitPage(Settings.Layout, Rows.Num(), FVector2D(Face2D.X - 24., Height - NaturalHeight(Bottom)), FVector2D(FMath::Clamp(560. + NameWidth, 620., 900.), Height / RowsPerColumn));
    PerPage = Fit.Rows * Fit.Columns;
    const int32 Pages = PageCount();
    Page %= Pages;
    if (Pages > 1)
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(20, 0, 0, 0)
            [Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiPage", "{0}/{1}"), Page + 1, Pages), 28, TextPrimary, true)];

    // Always as many slots as a page holds, so rows keep their height on a short one. Rows read down, tiles across.
    const auto Table = SNew(SHorizontalBox);
    for (int32 Column = 0; Column < Fit.Columns; ++Column)
    {
        const auto List = SNew(SVerticalBox);
        for (int32 Slot = 0; Slot < Fit.Rows; ++Slot)
        {
            const int32 At = Page * PerPage + (Fit.bTiles ? Slot * Fit.Columns + Column : Column * Fit.Rows + Slot);
            TSharedRef<SWidget> Box = SNullWidget::NullWidget;
            if (Rows.IsValidIndex(At))
                Box = SNew(SDPIScaler).DPIScale(float(Fit.Scale))[Fit.bTiles ? SensorFace(Rows[At], Fit.Scale) : RowFace(Rows[At], Slot % 2 == 1, Fit.Scale)];
            List->AddSlot().FillHeight(1).Padding(0, 0, 0, Fit.bTiles && Slot + 1 < Fit.Rows ? 10 : 3)[Box];
        }
        Table->AddSlot().FillWidth(1).Padding(Column ? 8 : 0, 0, 0, 0)[List];
    }
    Lines->AddSlot().FillHeight(1).Padding(12, 10, 12, 6)[Table];
    Lines->AddSlot().AutoHeight()[Bottom];
    return Surface(Lines, FSlateColor(Face), FMargin(0));
}
