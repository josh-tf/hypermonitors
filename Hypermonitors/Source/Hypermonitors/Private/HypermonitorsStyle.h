#pragma once
// Shared Slate helpers of the displays and windows: Hyperbelt's and Hypermachines' colours, font, buttons and fields.
// Client only: everything here makes text or widgets. Inline and in a namespace, so unity builds don't clash.
#include "Brushes/SlateColorBrush.h"
#include "Rendering/DrawElements.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Font.h"
#include "HypermonitorsTypes.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace HypermonitorsUi
{
inline FLinearColor Hex(const TCHAR *Value) { return FLinearColor(FColor::FromHex(Value)); }
inline const FLinearColor TextPrimary = Hex(TEXT("E8E8E8")), TextMuted = Hex(TEXT("ADADAD")), Orange = Hex(TEXT("E8963C"));
inline const FLinearColor Green = Hex(TEXT("5FBF6A")), Red = Hex(TEXT("E5483A")), Amber = Hex(TEXT("F2C14E")), Grey = Hex(TEXT("6A6E74"));
inline const FLinearColor Panel = Hex(TEXT("202021")), PanelRaised = Hex(TEXT("333333")), Well = Hex(TEXT("141414"));
inline const FLinearColor Face = Hex(TEXT("0F1012")), FaceAlarm = Hex(TEXT("3A100C")), RowAlarm = Hex(TEXT("7A1E15")), Track = Hex(TEXT("3A3D42"));

inline FSlateFontInfo Font(float Size, bool bBold = false)
{
    Size *= .9f;
    // The game's composite font, so its weights and language fallbacks resolve.
    static TStrongObjectPtr<UFont> Family(LoadObject<UFont>(nullptr, TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText")));
    return Family.IsValid() ? FSlateFontInfo(Family.Get(), Size, bBold ? TEXT("Bold") : TEXT("Regular"))
                            : FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
}
/** One line, cut with an ellipsis where it doesn't fit. */
inline TSharedRef<STextBlock> Line(const TAttribute<FText> &Value, float Size, const TAttribute<FSlateColor> &Color = TextPrimary, bool bBold = false)
{
    return SNew(STextBlock).Text(Value).Font(Font(Size, bBold)).ColorAndOpacity(Color).OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}
/** One line, drawn smaller where it doesn't fit, so never cut. The names of machines are longest in German, French and Russian. */
inline TSharedRef<SWidget> Fitted(const FText &Value, float Size, const FLinearColor &Color = TextPrimary, bool bBold = false)
{
    return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left).VAlign(VAlign_Center)
        [SNew(STextBlock).Text(Value).Font(Font(Size, bBold)).ColorAndOpacity(Color)];
}
/** Wraps. Not on a display: wrapping needs a second frame, and those draw once. */
inline TSharedRef<STextBlock> Text(const TAttribute<FText> &Value, float Size = 15, const FLinearColor &Color = TextPrimary, bool bBold = false)
{
    return SNew(STextBlock).Text(Value).Font(Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(true);
}
/** Lighter than the panels, and a darker orange that white text reads on. */
inline const FLinearColor ButtonGrey = Hex(TEXT("414141")), ButtonOrange = Hex(TEXT("8F5015"));
/** A button for the keyboard too: the game never draws the focus, and leaves Enter and Space out of its menus. */
class SHypermonitorsButton : public SButton
{
  public:
    virtual FReply OnKeyDown(const FGeometry &Geometry, const FKeyEvent &Key) override
    {
        if (Key.GetKey() != EKeys::Enter && Key.GetKey() != EKeys::SpaceBar)
            return SButton::OnKeyDown(Geometry, Key);
        return Key.IsRepeat() ? FReply::Handled() : ExecuteOnClick();
    }
    virtual int32 OnPaint(const FPaintArgs &Args, const FGeometry &Geometry, const FSlateRect &Culling, FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &Parent, bool bParentEnabled) const override
    {
        Layer = SButton::OnPaint(Args, Geometry, Culling, Out, Layer, Parent, bParentEnabled);
        // Not after a click.
        if (HasAnyUserFocus().Get(EFocusCause::Cleared) != EFocusCause::Navigation)
            return Layer;
        static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 0.f, FLinearColor::White, 2.f);
        FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(), &Ring, ESlateDrawEffect::None, FLinearColor::Transparent);
        return Layer;
    }
};
/** Shades of the button's own colour, its ButtonColorAndOpacity. */
inline const FButtonStyle &ButtonStyle()
{
    static const FButtonStyle Style = [] {
        FButtonStyle V;
        V.SetNormal(FSlateColorBrush(FLinearColor::White));
        V.SetHovered(FSlateColorBrush(FLinearColor(1.5f, 1.5f, 1.5f)));
        V.SetPressed(FSlateColorBrush(FLinearColor(2.2f, 2.2f, 2.2f)));
        V.SetDisabled(FSlateColorBrush(FLinearColor(.4f, .4f, .4f)));
        V.SetNormalPadding(FMargin(10, 5));
        V.SetPressedPadding(FMargin(10, 5));
        return V;
    }();
    return Style;
}
inline const FEditableTextBoxStyle &InputStyle()
{
    static const FEditableTextBoxStyle Style = [] {
        auto V = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>(TEXT("NormalEditableTextBox"));
        V.SetFont(Font(17)).SetForegroundColor(TextPrimary).SetFocusedForegroundColor(TextPrimary).SetBackgroundColor(FLinearColor::White).SetPadding(FMargin(12, 7));
        V.SetBackgroundImageNormal(FSlateColorBrush(Well));
        V.SetBackgroundImageHovered(FSlateColorBrush(Hex(TEXT("202020"))));
        V.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Hex(TEXT("3A2F22")), 0.f, Orange, 2.f));
        V.SetBackgroundImageReadOnly(FSlateColorBrush(Hex(TEXT("242424"))));
        return V;
    }();
    return Style;
}
inline TSharedRef<SWidget> Surface(const TSharedRef<SWidget> &Body, const TAttribute<FSlateColor> &Color = FSlateColor(Panel), const FMargin &Padding = FMargin(12))
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"))).BorderBackgroundColor(Color).Padding(Padding)[Body];
}
/** Orange while Active says so: a primary button, or the chosen one of several. */
inline TSharedRef<SWidget> Action(const TAttribute<FText> &Label, TFunction<FReply()> Callback, TFunction<bool()> Active = nullptr)
{
    return SNew(SHypermonitorsButton)
        .ButtonStyle(&ButtonStyle())
        .ContentPadding(FMargin(10, 5))
        .ButtonColorAndOpacity_Lambda([Active] { return FSlateColor(Active && Active() ? ButtonOrange : ButtonGrey); })
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        .OnClicked_Lambda([Callback] { return Callback(); })
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                 [SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)]];
}

inline FText AllNetworks() { return NSLOCTEXT("Hypermonitors", "UiAllNetworks", "All networks"); }
/** What an alarm says beside its red, so colour is never the only sign. Empty without one. */
inline FText AlarmText(const FHypermonitorsReading &Reading)
{
    return Reading.Alarm == EHypermonitorsAlarm::Low    ? NSLOCTEXT("Hypermonitors", "UiTooLow", "TOO LOW")
           : Reading.Alarm == EHypermonitorsAlarm::High ? NSLOCTEXT("Hypermonitors", "UiTooHigh", "TOO HIGH")
                                                        : FText::GetEmpty();
}
/** AlarmText in white on dark red, as red text is hard to read on the windows' greys. Takes no room without an alarm. */
inline TSharedRef<SWidget> AlarmBadge(TFunction<FHypermonitorsReading()> Read, float Size)
{
    const auto Badge = Surface(Line(TAttribute<FText>::CreateLambda([Read] { return AlarmText(Read()); }), Size, FLinearColor::White, true), FSlateColor(RowAlarm), FMargin(3, 1));
    Badge->SetVisibility(TAttribute<EVisibility>::CreateLambda([Read] { return Read().Alarm == EHypermonitorsAlarm::None ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }));
    return Badge;
}
/** Of no kind, so amounts of it have no unit, but the same decimals. */
inline FHypermonitorsReading Unitless(const FHypermonitorsReading &Reading)
{
    FHypermonitorsReading Out;
    if (Reading.Metric == EHypermonitorsMetric::Coupons)
        Out.Metric = Reading.Metric;
    return Out;
}
/** The headline split, to draw the unit smaller; the number alone if the language puts the unit elsewhere. */
inline void Headline(const FHypermonitorsReading &Reading, FText &Number, FText &Unit)
{
    Number = HypermonitorsText::Amount(Unitless(Reading), Reading.Value);
    FString Whole = HypermonitorsText::Amount(Reading, Reading.Value).ToString();
    if (Whole.RemoveFromStart(Number.ToString()))
        Unit = FText::FromString(Whole.TrimStart());
    else
        Number = FText::FromString(Whole);
}
inline FLinearColor BarColor(const FHypermonitorsReading &Reading)
{
    const bool bFull = Reading.Share() >= .9f;
    if (Reading.Alarm != EHypermonitorsAlarm::None)
        return Red;
    if (Reading.Kind == EHypermonitorsKind::Grid) // full is where the fuse blows
        return bFull ? Red : Green;
    return bFull ? Green : Orange;
}
inline FLinearColor StatusColor(const FHypermonitorsReading &Reading)
{
    if (Reading.Alarm != EHypermonitorsAlarm::None || Reading.IsOut())
        return Red;
    if (Reading.Kind == EHypermonitorsKind::None)
        return Grey;
    return Reading.IsStopped() ? Amber : Green;
}
/** Share is 0..1, fixed: a changed reading makes a new face. */
inline TSharedRef<SWidget> Bar(float Share, const FLinearColor &Color, float Height)
{
    return SNew(SBox).HeightOverride(Height)[Surface(
        SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(Share)[Surface(SNullWidget::NullWidget, FSlateColor(Color), FMargin(0))] +
            SHorizontalBox::Slot().FillWidth(1.f - Share)[SNullWidget::NullWidget],
        FSlateColor(Track), FMargin(0))];
}

/** A page of a screen: this many boxes across and down, drawn this much bigger than designed. */
struct FPage
{
    int32 Columns = 1, Rows = 1;
    double Scale = 1.;
    bool bTiles = false;
};
/** The page on which Count boxes are biggest and leave the least empty. Row is the smallest a row can be and still read well; its
 *  names take RowWidth. More than fit at that size go on more pages. */
inline FPage FitPage(EHypermonitorsLayout Layout, int32 Count, const FVector2D &Area, const FVector2D &Row)
{
    Count = FMath::Max(1, Count);
    FPage Best;
    int32 BestPages = MAX_int32;
    const auto Try = [&](FVector2D Box, int32 From, int32 To, double Least, double Most, bool bTiles) {
        for (int32 Columns = From; Columns <= To; ++Columns)
        {
            const double Width = Area.X / Columns, Smallest = FMath::Min(Least, Width / Box.X);
            const int32 Fits = FMath::Max(1, FMath::FloorToInt32(Area.Y / (Box.Y * Smallest) + .01));
            const int32 Pages = FMath::DivideAndRoundUp(Count, Fits * Columns);
            // Spread evenly, so the last page isn't one row on an empty screen.
            const int32 Rows = FMath::DivideAndRoundUp(FMath::DivideAndRoundUp(Count, Pages), Columns);
            const double Scale = FMath::Min3(Width / Box.X, Area.Y / Rows / Box.Y, Most);
            if (Pages < BestPages || (Pages == BestPages && Scale > Best.Scale + .01))
            {
                Best = {Columns, Rows, Scale, bTiles};
                BestPages = Pages;
            }
        }
    };
    const FVector2D Tile(560., 280.); // an Inline Monitor's face
    // Rows shrink a little where that saves a page.
    constexpr double SmallestTile = .7, SmallestRow = .8;
    if (Layout == EHypermonitorsLayout::Auto)
        Try(Row, 1, FMath::Max(1, int32(Area.X / Row.X)), SmallestRow, 2.5, false);
    else if (Layout == EHypermonitorsLayout::OneColumn)
        Try(Row, 1, 1, SmallestRow, 2.5, false);
    else if (Layout == EHypermonitorsLayout::TwoColumns) // asked for: narrower than that cuts long names off
        Try(FVector2D(FMath::Clamp(Area.X / 2., FMath::Min(700., Row.X), Row.X), Row.Y), 2, 2, SmallestRow, 2.5, false);
    if (Layout == EHypermonitorsLayout::Auto || Layout == EHypermonitorsLayout::Tiles)
        Try(Tile, 1, FMath::Max(1, int32(Area.X / (Tile.X * SmallestTile))), SmallestTile, 3.5, true);
    return Best;
}
/** The same for at most PerPage a page, if that many fit; 0 is no limit. OutShows: how many a page shows. */
inline FPage FitPage(EHypermonitorsLayout Layout, int32 Count, const FVector2D &Area, const FVector2D &Row, int32 PerPage, int32 &OutShows)
{
    if (PerPage > 0 && PerPage < Count)
        if (const FPage Asked = FitPage(Layout, PerPage, Area, Row); Asked.Rows * Asked.Columns >= PerPage)
        {
            OutShows = PerPage;
            return Asked;
        }
    const FPage Best = FitPage(Layout, Count, Area, Row);
    OutShows = Best.Rows * Best.Columns;
    return Best;
}

/** A typed alarm: "1,200", "1 200", "0.5", "0,5". Blank is off (-1). False when it can't be read; the self-test covers it.
 *  A comma or point is a thousands separator when three digits follow and the number doesn't start with 0. */
inline bool ParseAmount(const FString &Typed, float &Out)
{
    FString Kept, Number;
    for (const TCHAR Char : Typed)
        if (!FChar::IsWhitespace(Char) && Char != 0x00A0 && Char != 0x2007 && Char != 0x2009 && Char != 0x202F && Char != '\'' && Char != 0x2019)
            Kept.AppendChar(Char);
    Out = -1.f;
    if (Kept.IsEmpty())
        return true;
    const auto IsDigit = [&Kept](int32 At) { return Kept.IsValidIndex(At) && Kept[At] >= '0' && Kept[At] <= '9'; };
    bool bPoint = false, bDigits = false;
    for (int32 At = 0; At < Kept.Len(); ++At)
    {
        if (IsDigit(At))
        {
            Number.AppendChar(Kept[At]);
            bDigits = true;
            continue;
        }
        if (Kept[At] != '.' && Kept[At] != ',')
            return false;
        const bool bThousands = bDigits && !bPoint && Kept[0] != '0' && IsDigit(At + 1) && IsDigit(At + 2) && IsDigit(At + 3) && !IsDigit(At + 4);
        if (bThousands)
            continue;
        if (bPoint)
            return false;
        Number.AppendChar('.');
        bPoint = true;
    }
    if (bDigits)
        Out = float(FCString::Atod(*Number));
    return bDigits;
}
/** For a field: no thousands separators and at most two decimals, which ParseAmount reads back as they are. */
inline FString TypedAmount(float Value)
{
    if (Value < 0.f)
        return FString();
    FString Number = FString::Printf(TEXT("%.2f"), Value);
    while (Number.EndsWith(TEXT("0")))
        Number.LeftChopInline(1);
    Number.RemoveFromEnd(TEXT("."));
    return Number;
}
} // namespace HypermonitorsUi
