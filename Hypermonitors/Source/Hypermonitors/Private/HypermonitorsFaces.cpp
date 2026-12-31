// How readings are drawn: on monitors and screens (HypermonitorsDisplay) and in the Board's editor.
#include "HypermonitorsFaces.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGIconDatabaseSubsystem.h"
#include "HypermonitorsGraph.h"
#include "HypermonitorsStyle.h"
#include "Resources/FGItemDescriptor.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SCanvas.h"

TSharedRef<SWidget> FHypermonitorsFaces::Icon(const FHypermonitorsReading &Of, float Size, double Scale)
{
    UTexture2D *Texture = nullptr;
    if (Of.Item)
    {
        // The small icon is 64 px.
        Texture = Size * Scale > 64. ? UFGItemDescriptor::GetBigIcon(Of.Item) : UFGItemDescriptor::GetSmallIcon(Of.Item);
        Texture = Texture ? Texture : UFGItemDescriptor::GetSmallIcon(Of.Item);
    }
    return Picture(Texture, Size);
}

TSharedRef<SWidget> FHypermonitorsFaces::Picture(UTexture2D *Texture, float Size)
{
    const auto Holder = SNew(SBox).WidthOverride(Size).HeightOverride(Size);
    if (Texture)
    {
        Icons.Emplace(Texture);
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

UTexture2D *FHypermonitorsFaces::NetworkIcon(const FHypermonitorsReading &Of)
{
    if (Of.Icon.IconID == INDEX_NONE)
        return nullptr;
    // Faces are only drawn on a client or host, which has one world.
    const auto *Database = AFGIconDatabaseSubsystem::Get(static_cast<const UWorld *>(GWorld));
    const int32 Local = Database && Database->IsInitialized() ? Database->ResolvePersistentGlobalIconId(Of.Icon) : INDEX_NONE;
    auto *Texture = Local == INDEX_NONE ? nullptr : Cast<UTexture2D>(Database->GetIconTextureFromIconID(Local));
    bIconsLoading |= !Texture; // the game's icon list may still be on its way
    return Texture;
}

TSharedRef<SWidget> FHypermonitorsFaces::Named(const FHypermonitorsRow &Row, int32 FontSize, bool bBold)
{
    using namespace HypermonitorsUi;
    const TSharedRef<SWidget> Name = Fitted(HypermonitorsText::Title(Row.Name, Row.Reading), FontSize, TextPrimary, bBold);
    UTexture2D *Texture = NetworkIcon(Row.Reading);
    if (!Texture)
        return Name;
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[Picture(Texture, FontSize * 1.3f)] +
           SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Name];
}

TSharedRef<SWidget> FHypermonitorsFaces::Sensor(const FHypermonitorsRow &Row, double Scale, float Below, float Above)
{
    using namespace HypermonitorsUi;
    const FHypermonitorsReading &InReading = Row.Reading;
    // A graph needs its history: a screen sends only so many.
    // And a building that makes nothing often draws the same all the time: that line says nothing.
    const bool bFlat = InReading.Kind == EHypermonitorsKind::Consumer && Row.History.Num() && FMath::Max(Row.History) - FMath::Min(Row.History) < .1f;
    const bool bGraph = Row.Face == EHypermonitorsFace::Graph && Row.History.Num() >= 2 && !bFlat, bSign = Row.Face == EHypermonitorsFace::Sign;
    const bool bAlarm = InReading.Alarm != EHypermonitorsAlarm::None;
    const float Share = InReading.Share();
    const auto Lines = SNew(SVerticalBox);
    const auto Top = SNew(SHorizontalBox);
    const bool bState = InReading.IsState() && !bGraph;
    const FText Subject = HypermonitorsText::Subject(Row.Name, InReading);
    if (bState) // its name is the big part, so here what it is and where it belongs
        Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Fitted(Subject, 27, TextMuted)];
    else
        Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Named(Row, 27, true)];
    if (bAlarm)
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Surface(Line(AlarmText(InReading), 24, FLinearColor::White, true), FSlateColor(Red), FMargin(12, 0))];
    Lines->AddSlot().AutoHeight()[Top];
    if (!bState && !Subject.IsEmpty())
        Lines->AddSlot().AutoHeight()[Fitted(Subject, 22, TextMuted)];
    const FLinearColor JobColor = InReading.IsOut() ? Red : InReading.IsStopped() ? Amber : TextMuted;
    if (InReading.Kind == EHypermonitorsKind::None)
    {
        Lines->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Line(HypermonitorsText::Status(InReading), 44, TextMuted, true)];
        return Surface(Surface(Lines, FSlateColor(Face), FMargin(18, 10)), FSlateColor(Track), FMargin(6));
    }
    if (bState)
    {
        static const FSlateRoundedBoxBrush Dot(FLinearColor::White, 13.f);
        const auto Middle = SNew(SHorizontalBox);
        if (UTexture2D *Texture = NetworkIcon(InReading))
            Middle->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)[Picture(Texture, 96)];
        Middle->AddSlot().FillWidth(1)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)
            [SNew(STextBlock).Text(HypermonitorsText::Title(Row.Name, InReading)).Font(Font(bSign ? 110 : 84, true)).ColorAndOpacity(FLinearColor::White)]];
        Lines->AddSlot().FillHeight(1)[Middle];
        const auto Bottom = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [SNew(SImage).Image(&Dot).ColorAndOpacity(StatusColor(InReading)).DesiredSizeOverride(FVector2D(26, 26))] +
            SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Status(InReading), bSign ? 44 : 36, TextPrimary, true)];
        if (!bSign)
            Bottom->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[Line(HypermonitorsText::Amount(InReading, InReading.Value), 23, TextMuted)];
        Lines->AddSlot().AutoHeight()[Bottom];
        return Surface(Surface(Lines, FSlateColor(bAlarm ? FaceAlarm : Face), FMargin(18, 8)), FSlateColor(bAlarm ? Red : Track), FMargin(bAlarm ? 10 : 6));
    }
    FText Number, Unit;
    Headline(InReading, Number, Unit);
    if (bGraph)
    {
        // What it is and how much on one line, the rest for the line itself.
        const bool bStill = InReading.IsState() || InReading.IsOut() || InReading.IsStopped();
        const FText What = bStill ? HypermonitorsText::Status(InReading) : HypermonitorsText::Metric(InReading);
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) +
                                      SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Fitted(What, 22, JobColor)] +
                                      SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[Line(HypermonitorsText::Amount(InReading, InReading.Value), 27, FLinearColor::White, true)]];
        const FHypermonitorsReading Plain = Unitless(InReading); // the unit is above, and would not fit twice
        const auto Graph = SNew(SHypermonitorsGraph).Thick(5.f);
        Graph->Show(Row.History, Below, Above);
        Lines->AddSlot().FillHeight(1).Padding(0, 6)[Surface(Graph, FSlateColor(Well), FMargin(6))];
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) +
                                      SHorizontalBox::Slot().FillWidth(1)[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiLowest", "Lowest: {0}"), HypermonitorsText::Amount(Plain, FMath::Min(Row.History))), 20, TextMuted)] +
                                      SHorizontalBox::Slot().AutoWidth()[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiHighest", "Highest: {0}"), HypermonitorsText::Amount(Plain, FMath::Max(Row.History))), 20, TextMuted)]];
        return Surface(Surface(Lines, FSlateColor(bAlarm ? FaceAlarm : Face), FMargin(18, 8)), FSlateColor(bAlarm ? Red : Track), FMargin(bAlarm ? 10 : 6));
    }
    const auto Middle = SNew(SHorizontalBox);
    if (InReading.Item)
        Middle->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)[Icon(InReading, 80, Scale)];
    Middle->AddSlot().FillWidth(1)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)
        [SNew(SHorizontalBox) +
         SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(STextBlock).Text(Number).Font(Font(bSign ? 150 : 84, true)).ColorAndOpacity(FLinearColor::White)] +
         SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(14, 0, 0, bSign ? 28 : 16)[SNew(STextBlock).Text(Unit).Font(Font(bSign ? 50 : 34)).ColorAndOpacity(TextMuted)]]];
    Lines->AddSlot().FillHeight(1)[Middle];
    if (Share >= 0.f && !bSign)
        Lines->AddSlot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Bar(Share, BarColor(InReading), 22)] +
                                      SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[Line(FText::AsPercent(Share), 27, TextPrimary, true)]];
    Lines->AddSlot().AutoHeight()[bSign ? Fitted(HypermonitorsText::Summary(InReading), 25, JobColor) : Line(HypermonitorsText::Detail(InReading, false), 23, JobColor)];
    return Surface(Surface(Lines, FSlateColor(bAlarm ? FaceAlarm : Face), FMargin(18, 8)), FSlateColor(bAlarm ? Red : Track), FMargin(bAlarm ? 10 : 6));
}

TSharedRef<SWidget> FHypermonitorsFaces::RowLine(const FHypermonitorsRow &Row, bool bShaded, double Scale, bool bNetwork)
{
    using namespace HypermonitorsUi;
    // Bigger than half its side: a round dot.
    static const FSlateRoundedBoxBrush Dot(FLinearColor::White, 10.f);
    const FHypermonitorsReading &Of = Row.Reading;
    const bool bAlarm = Of.Alarm != EHypermonitorsAlarm::None, bNothing = Of.Kind == EHypermonitorsKind::None;
    const float Share = Of.Share();
    // Over the bar: what matters most about the reading.
    const FText Note = bAlarm                                                                                        ? AlarmText(Of)
                       : Of.IsState()                                                                          ? HypermonitorsText::Amount(Of, Of.Value)
                       : !Of.IsStopped() && (Of.Status == EHypermonitorsStatus::None || Of.Status == EHypermonitorsStatus::Running) ? (Share >= 0.f ? FText::AsPercent(Share) : FText::GetEmpty())
                                                                                                               : HypermonitorsText::Status(Of);
    const auto Last = SNew(SVerticalBox);
    Last->AddSlot().AutoHeight().HAlign(HAlign_Right)[Fitted(Note, 18, bAlarm ? FLinearColor::White : TextPrimary, bAlarm)];
    if (Share >= 0.f)
        Last->AddSlot().AutoHeight()[Bar(Share, BarColor(Of), 9)];
    const auto Name = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Named(Row, 21)];
    TArray<FText> Under = {HypermonitorsText::Subject(Row.Name, Of)};
    if (bNetwork)
        Under.Add(HypermonitorsText::NetworkName(Row.Network));
    Under.RemoveAll([](const FText &Each) { return Each.IsEmpty(); });
    if (Under.Num())
        Name->AddSlot().AutoHeight()[Fitted(FText::Join(INVTEXT(" · "), Under), 14, TextMuted)];
    return Surface(SNew(SHorizontalBox) +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SImage).Image(&Dot).ColorAndOpacity(StatusColor(Of)).DesiredSizeOverride(FVector2D(20, 20))] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0)[Icon(Of, 42, Scale)] +
                       SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Name] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 16, 0)
                           [Line(bNothing ? HypermonitorsText::Status(Of) : HypermonitorsText::Value(Of), bNothing ? 22 : 27,
                                 bNothing ? TextMuted : FLinearColor::White, !bNothing)] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(136)[Last]],
                   FSlateColor(bAlarm ? RowAlarm : bShaded ? Hex(TEXT("23262A")) : Hex(TEXT("17191C"))), FMargin(12, 0));
}

TSharedRef<SWidget> FHypermonitorsFaces::HandheldRow(const FHypermonitorsRow &Row, bool bShaded)
{
    using namespace HypermonitorsUi;
    const FHypermonitorsReading &Of = Row.Reading;
    const bool bAlarm = Of.Alarm != EHypermonitorsAlarm::None, bNothing = Of.Kind == EHypermonitorsKind::None;
    const auto Name = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Named(Row, 27)];
    TArray<FText> Under = {HypermonitorsText::Subject(Row.Name, Of)};
    if (Of.IsStopped() && !Of.IsState()) // why it is 0
        Under.Insert(HypermonitorsText::Status(Of), 0);
    Under.Insert(AlarmText(Of), 0);
    Under.RemoveAll([](const FText &Each) { return Each.IsEmpty(); });
    if (Under.Num())
        Name->AddSlot().AutoHeight()[Fitted(FText::Join(INVTEXT(" · "), Under), 17, bAlarm ? FLinearColor::White : TextMuted)];
    const auto Lines = SNew(SVerticalBox) +
                       SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
                           [SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Name] +
                            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)
                                [Line(bNothing || Of.IsOut() ? HypermonitorsText::Status(Of) : HypermonitorsText::Value(Of), 36, bNothing ? TextMuted : FLinearColor::White, true)]];
    if (Of.Share() >= 0.f)
        Lines->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Bar(Of.Share(), BarColor(Of), 11)];
    return Surface(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(8)[Surface(SNullWidget::NullWidget, FSlateColor(StatusColor(Of)), FMargin(0))]] +
                       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0)[Icon(Of, 60)] + SHorizontalBox::Slot().FillWidth(1)[Lines],
                   FSlateColor(bAlarm ? RowAlarm : bShaded ? Hex(TEXT("23262A")) : Hex(TEXT("17191C"))), FMargin(0, 0, 14, 0));
}

TSharedRef<SWidget> FHypermonitorsFaces::Total(const FHypermonitorsRow &Row, double Scale)
{
    using namespace HypermonitorsUi;
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[Icon(Row.Reading, 34, Scale)] +
           SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(HypermonitorsText::Name(Row.Name, Row.Reading), 22)] +
           SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[Line(HypermonitorsText::Value(Row.Reading), 23, FLinearColor::White, true)];
}

TSharedRef<SWidget> FHypermonitorsFaces::Table(const HypermonitorsUi::FPage &Fit, int32 Page, TFunctionRef<TSharedRef<SWidget>(int32, int32)> Make)
{
    // Always as many slots as a page holds, so rows keep their height on a short one. Rows read down, tiles across.
    const auto Out = SNew(SHorizontalBox);
    for (int32 Column = 0; Column < Fit.Columns; ++Column)
    {
        const auto List = SNew(SVerticalBox);
        for (int32 Slot = 0; Slot < Fit.Rows; ++Slot)
        {
            const int32 At = Page * Fit.Rows * Fit.Columns + (Fit.bTiles ? Slot * Fit.Columns + Column : Column * Fit.Rows + Slot);
            List->AddSlot().FillHeight(1).Padding(0, 0, 0, Fit.bTiles && Slot + 1 < Fit.Rows ? 10 : 3)[SNew(SDPIScaler).DPIScale(float(Fit.Scale))[Make(At, Slot)]];
        }
        Out->AddSlot().FillWidth(1).Padding(Column ? 8 : 0, 0, 0, 0)[List];
    }
    return Out;
}

double FHypermonitorsFaces::PixelsPerCm(const FVector2D &SizeCm)
{
    if (SizeCm.X < 50.) // the Handheld Monitor
        return 60.;
    // A monitor (140 cm wide) is read from nearer than a screen; and the biggest screens' textures stay under 4,000 across.
    return SizeCm.X <= 200. ? 4. : FMath::Min(2.5, 3950. / SizeCm.X);
}

FVector2D FHypermonitorsFaces::BoardArea(const FVector2D &Face) { return FVector2D(Face.X, Face.Y - (HasTitle(Face) ? TitleHeight + 5. : 0.)); }

TSharedRef<SWidget> FHypermonitorsFaces::Listed(const FHypermonitorsTile &Tile, const TArray<FHypermonitorsRow> &Rows, const FVector2D &Size, bool bAlarmsFirst, int32 Page, int32 &Pages)
{
    using namespace HypermonitorsUi;
    const bool bTotals = Tile.Kind == EHypermonitorsTile::Totals;
    TArray<FHypermonitorsRow> Of = Rows.FilterByPredicate([Network = Tile.Text.TrimEnd()](const FHypermonitorsRow &Row) { return Row.Network == Network; });
    if (bTotals)
        Of = HypermonitorsText::Totals(Of);
    else if (bAlarmsFirst)
        Of.StableSort([](const FHypermonitorsRow &A, const FHypermonitorsRow &B) { return A.Reading.Alarm != EHypermonitorsAlarm::None && B.Reading.Alarm == EHypermonitorsAlarm::None; });
    const double Head = FMath::Clamp(Size.Y * .14, 34., 80.);
    const FVector2D Area(Size.X - 24., Size.Y - Head - 22.);
    const FPage Fit = FitPage(Area.X > Area.Y * 3.5 ? EHypermonitorsLayout::TwoColumns : EHypermonitorsLayout::OneColumn, Of.Num(), Area, bTotals ? FVector2D(480., 44.) : FVector2D(640., 58.));
    const int32 Own = FMath::Max(1, FMath::DivideAndRoundUp(Of.Num(), Fit.Rows * Fit.Columns));
    Pages = FMath::Max(Pages, Own);
    const FText Network = HypermonitorsText::NetworkName(Tile.Text);
    const auto Title = SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [Line(bTotals ? FText::Format(NSLOCTEXT("Hypermonitors", "UiTotalsOf", "Totals, {0}"), Network) : Network, float(Head * .5), TextPrimary, true)];
    if (Own > 1)
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center)[Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiPage", "{0}/{1}"), Page % Own + 1, Own), float(Head * .4), TextMuted, true)];
    TSharedRef<SWidget> Body = SNullWidget::NullWidget;
    if (Of.IsEmpty())
        Body = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Line(bTotals ? NSLOCTEXT("Hypermonitors", "UiNoTotals", "Nothing to add up yet.") : NSLOCTEXT("Hypermonitors", "UiNoneListed", "No sensors on this network yet."), float(Head * .5), TextMuted)];
    else
        Body = Table(Fit, Page % Own, [&](int32 At, int32 Slot) -> TSharedRef<SWidget> {
            return !Of.IsValidIndex(At) ? SNullWidget::NullWidget : bTotals ? Total(Of[At], Fit.Scale) : RowLine(Of[At], Slot % 2 == 1, Fit.Scale);
        });
    return Surface(Surface(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(float(Head))[Surface(Title, FSlateColor(Hex(TEXT("2B2E33"))), FMargin(14, 0))]] +
                               SVerticalBox::Slot().FillHeight(1).Padding(bTotals ? 14 : 6, 5)[Body],
                           FSlateColor(HypermonitorsUi::Face), FMargin(0)),
                   FSlateColor(Track), FMargin(6));
}

TSharedRef<SWidget> FHypermonitorsFaces::Board(const TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsRow> &Rows, const FIntPoint &Grid, const FVector2D &Area, bool bAlarmsFirst, int32 Page, int32 &Pages)
{
    using namespace HypermonitorsUi;
    constexpr double Gap = 10.;
    const FVector2D Place(Area.X / Grid.X, Area.Y / Grid.Y);
    const auto Canvas = SNew(SCanvas);
    for (const FHypermonitorsTile &Tile : Tiles)
    {
        const FVector2D Size(Tile.W * Place.X - Gap, Tile.H * Place.Y - Gap);
        TSharedRef<SWidget> Shown = SNullWidget::NullWidget;
        if (Tile.Kind == EHypermonitorsTile::Heading)
            Shown = SNew(SDPIScaler).DPIScale(float(Size.Y / 110.))
                [SNew(SVerticalBox) +
                 SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Bottom).Padding(6, 0)[Line(Tile.Text.IsEmpty() ? NSLOCTEXT("Hypermonitors", "UiHeading", "Heading") : FText::FromString(Tile.Text), 44,
                                                                                             Tile.Text.IsEmpty() ? TextMuted : TextPrimary, true)] +
                 SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(5)[Surface(SNullWidget::NullWidget, FSlateColor(Orange), FMargin(0))]]];
        else if (Tile.Kind != EHypermonitorsTile::Sensor)
            Shown = Listed(Tile, Rows, Size, bAlarmsFirst, Page, Pages);
        else if (const FHypermonitorsRow *Row = Rows.FindByPredicate([&Tile](const FHypermonitorsRow &Each) { return Each.Id == Tile.Id; }))
        {
            FHypermonitorsRow Own = *Row;
            if (Tile.bOwnLook)
                Own.Face = Tile.Look;
            const double Scale = FMath::Min(Size.X / 560., Size.Y / 280.); // an Inline Monitor's face
            Shown = SNew(SDPIScaler).DPIScale(float(Scale))[Sensor(Own, Scale)];
        }
        Canvas->AddSlot().Position(FVector2D(Tile.X * Place.X + Gap / 2., Tile.Y * Place.Y + Gap / 2.)).Size(Size)[Shown];
    }
    return Canvas;
}
