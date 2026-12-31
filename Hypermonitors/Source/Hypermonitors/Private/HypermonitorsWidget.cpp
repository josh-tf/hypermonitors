// The windows of sensors and screens: Hyperbelt's Flux window's look, close path and keys.
#include "HypermonitorsWidget.h"
#include "Brushes/SlateNoResource.h"
#include "FGHUD.h"
#include "FGInputLibrary.h"
#include "FGPlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "HypermonitorsBoardEditor.h"
#include "HypermonitorsBuildings.h"
#include "HypermonitorsGraph.h"
#include "HypermonitorsHandheld.h"
#include "HypermonitorsStyle.h"
#include "HypermonitorsSubsystem.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "UI/FGGameUI.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Views/SListView.h"

namespace
{
constexpr float WindowPollSeconds = 2.f;

bool IsTyping()
{
    const TSharedPtr<SWidget> Focus = FSlateApplication::Get().GetKeyboardFocusedWidget();
    return Focus && Focus->GetType() == FName(TEXT("SEditableText"));
}
FText WindowUseKey(APlayerController *Player)
{
    const FText Key = Player ? UFGInputLibrary::GetInputActionNameAsText(Player, FName(TEXT("PlayerActions_Use"))) : FText();
    return Key.IsEmpty() ? FText::FromString(TEXT("E")) : Key;
}
TSharedRef<SWidget> WindowLabel(const TAttribute<FText> &Value) { return HypermonitorsUi::Line(Value, 12, HypermonitorsUi::TextMuted, true); }
/** An option: a box, filled while Get says so, and its name. */
TSharedRef<SWidget> WindowOption(const FText &Name, TFunction<bool()> Get, TFunction<void()> Flip)
{
    using namespace HypermonitorsUi;
    const auto Tick = SNew(SBox).WidthOverride(20).HeightOverride(20)[Surface(
        Surface(SNew(SBox).Visibility_Lambda([Get] { return Get() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })[Surface(SNullWidget::NullWidget, FSlateColor(Orange), FMargin(0))],
                FSlateColor(Well), FMargin(3)),
        FSlateColor(TextMuted), FMargin(2))];
    return SNew(SHypermonitorsButton).ButtonStyle(&ButtonStyle()).ButtonColorAndOpacity(ButtonGrey).ContentPadding(FMargin(10, 5)).VAlign(VAlign_Center).OnClicked_Lambda([Flip] {
        Flip();
        return FReply::Handled();
    })[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[Tick] +
       SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(Name, 14)]];
}
/** What a sensor reads now, big. */
TSharedRef<SWidget> WindowLive(TFunction<FText()> Name, TFunction<FHypermonitorsReading()> Read)
{
    using namespace HypermonitorsUi;
    return Surface(
        SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight()[Line(TAttribute<FText>::CreateLambda(Name), 16)] +
            SVerticalBox::Slot().AutoHeight()
                [SNew(SHorizontalBox) +
                 SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Font(Font(30, true)).Text_Lambda([Read] {
                     const FHypermonitorsReading Reading = Read();
                     return Reading.Kind == EHypermonitorsKind::None || Reading.IsState() ? HypermonitorsText::Status(Reading) : HypermonitorsText::Amount(Reading, Reading.Value);
                 }).ColorAndOpacity_Lambda([Read] { return FSlateColor(Read().Alarm == EHypermonitorsAlarm::None ? Orange : FLinearColor::White); })] +
                 SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)[AlarmBadge(Read, 15)] +
                 SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[Line(TAttribute<FText>::CreateLambda([Read] {
                     const FHypermonitorsReading Reading = Read();
                     return Reading.Share() < 0.f ? FText::GetEmpty()
                                                  : FText::Format(NSLOCTEXT("Hypermonitors", "UiShareOf", "{0} of {1}"), FText::AsPercent(Reading.Share()), HypermonitorsText::Amount(Reading, Reading.Max));
                 }), 14)]] +
            SVerticalBox::Slot().AutoHeight()[Line(TAttribute<FText>::CreateLambda([Read] { return Read().Kind == EHypermonitorsKind::None ? FText::GetEmpty() : HypermonitorsText::Detail(Read()); }), 14, TextMuted)],
        FSlateColor(PanelRaised), FMargin(16, 10));
}
/** The last 10 minutes, with its highest and lowest. Makes the graph. */
TSharedRef<SWidget> WindowHistory(TSharedPtr<SHypermonitorsGraph> &Graph, TFunction<FHypermonitorsReading()> Read, TFunction<bool()> HasAlarms, float Height)
{
    using namespace HypermonitorsUi;
    // The graph's own numbers are in the text above and below it.
    SAssignNew(Graph, SHypermonitorsGraph);
    const TWeakPtr<SHypermonitorsGraph> Drawn = Graph;
    const auto Edge = [Drawn, Read](bool bHighest) {
        const TSharedPtr<SHypermonitorsGraph> Of = Drawn.Pin();
        if (!Of || Of->GetValues().Num() < 2)
            return bHighest ? NSLOCTEXT("Hypermonitors", "UiNoHistory", "The graph fills in as time passes.") : FText::GetEmpty();
        return bHighest ? FText::Format(NSLOCTEXT("Hypermonitors", "UiHighest", "Highest: {0}"), HypermonitorsText::Amount(Read(), FMath::Max(Of->GetValues())))
                        : FText::Format(NSLOCTEXT("Hypermonitors", "UiLowest", "Lowest: {0}"), HypermonitorsText::Amount(Read(), FMath::Min(Of->GetValues())));
    };
    return Surface(
        SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight()
                [SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Line(TAttribute<FText>::CreateLambda([Edge] { return Edge(true); }), 12, TextMuted)] +
                 SHorizontalBox::Slot().AutoWidth()[Line(TAttribute<FText>::CreateLambda([HasAlarms] {
                     return HasAlarms() ? NSLOCTEXT("Hypermonitors", "UiAlarmLines", "Red lines: the alarms") : FText::GetEmpty();
                 }), 12, TextMuted)]] +
            SVerticalBox::Slot().AutoHeight().Padding(0, 4)[SNew(SBox).HeightOverride(Height)[Graph.ToSharedRef()]] +
            SVerticalBox::Slot().AutoHeight()
                [SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Line(NSLOCTEXT("Hypermonitors", "UiTenMinutesAgo", "10 minutes ago"), 12, TextMuted)] +
                 SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center)[Line(TAttribute<FText>::CreateLambda([Edge] { return Edge(false); }), 12, TextMuted)] +
                 SHorizontalBox::Slot().AutoWidth()[Line(NSLOCTEXT("Hypermonitors", "UiNow", "Now"), 12, TextMuted)]],
        FSlateColor(Well), FMargin(12, 8));
}
/** A sensor in a list: its name, its network where Network gives it, its alarm and value. IsChosen: on orange, where only white reads. */
TSharedRef<SWidget> WindowRow(const TSharedPtr<FHypermonitorsRow> &Item, TFunction<FText()> Network, TFunction<bool()> IsChosen = nullptr)
{
    using namespace HypermonitorsUi;
    const auto Tone = [IsChosen](TFunction<FLinearColor()> Color) {
        return TAttribute<FSlateColor>::CreateLambda([IsChosen, Color] { return FSlateColor(IsChosen && IsChosen() ? FLinearColor::White : Color()); });
    };
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TAttribute<FText>::CreateLambda([Item] { return HypermonitorsText::Name(Item->Name, Item->Reading); }), 14, Tone([] { return TextPrimary; }))] +
                SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[Line(TAttribute<FText>::CreateLambda(Network), 12, Tone([] { return TextMuted; }))] +
                SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)[AlarmBadge([Item] { return Item->Reading; }, 12)] +
                SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 6, 0)[SNew(STextBlock).Font(Font(14, true)).Text_Lambda([Item] {
                    return Item->Reading.Kind == EHypermonitorsKind::None ? HypermonitorsText::Status(Item->Reading) : HypermonitorsText::Value(Item->Reading);
                }).ColorAndOpacity(Tone([Item] { return Item->Reading.Alarm != EHypermonitorsAlarm::None ? FLinearColor::White : Item->Reading.Kind == EHypermonitorsKind::None ? TextMuted : Orange; }))];
}
/** The box in front of a sensor in a list: orange with its place, or empty. */
TSharedRef<SWidget> WindowPlace(TFunction<bool()> IsOn, TFunction<int32()> Place)
{
    using namespace HypermonitorsUi;
    return SNew(SBox).WidthOverride(28).HeightOverride(24)[SNew(SBorder)
                                                                          .BorderImage(FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox")))
                                                                          .BorderBackgroundColor_Lambda([IsOn] { return FSlateColor(IsOn() ? Orange : Well); })
                                                                          .Padding(FMargin(0))
                                                                          .HAlign(HAlign_Center)
                                                                          .VAlign(VAlign_Center)[SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Well).Text_Lambda([Place] {
            const int32 At = Place();
            return At == INDEX_NONE ? FText::GetEmpty() : FText::AsNumber(At + 1);
        })]];
}
const FTableRowStyle &WindowRowStyle()
{
    static const FTableRowStyle RowStyle = [] {
        FTableRowStyle V;
        const FSlateNoResource None;
        V.SetEvenRowBackgroundBrush(None).SetEvenRowBackgroundHoveredBrush(None).SetOddRowBackgroundBrush(None).SetOddRowBackgroundHoveredBrush(None);
        return V;
    }();
    return RowStyle;
}
} // namespace

// --- Both windows ----------------------------------------------------------------------------------------------------

UHypermonitorsWindow::UHypermonitorsWindow(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
    mSupportsCaching = false;
    mSupportsStacking = false;
    SetIsFocusable(true);
    mUseKeyboard = true;
    mUseMouse = true;
    mCaptureInput = true;
    mDisablePlayerActions = true;
    mDisableBuildGunActions = true;
    mDisablePlayerEquipmentManagement = true;
    mFlushMouseKeysOnOpen = true;
    mDesiredHorizontalAlignment = HAlign_Fill;
    mDesiredVerticalAlignment = VAlign_Fill;
    mDesiredAlignmentSize = FSlateChildSize(ESlateSizeRule::Fill);
}

FText UHypermonitorsWindow::Title() const
{
    const AFGBuildable *Building = Cast<AFGBuildable>(mInteractObject);
    return Building ? Building->mDisplayName : FText::GetEmpty();
}

TSharedRef<SWidget> UHypermonitorsWindow::Footer()
{
    using namespace HypermonitorsUi;
    return Surface(
        SNew(SHorizontalBox) +
            SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)
                [SNew(SBox).MinDesiredWidth(140)[Action(NSLOCTEXT("Hypermonitors", "UiSave", "Save"), [this] { return Save(); }, [] { return true; })]] +
            SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiKeys", "{0} or Esc closes without saving"), WindowUseKey(GetOwningPlayer())), 12, TextMuted)] +
            SHorizontalBox::Slot().AutoWidth()[Action(NSLOCTEXT("Hypermonitors", "UiCancel", "Cancel"), [this] { return Close(); })],
        FSlateColor(PanelRaised), FMargin(14, 10));
}

TSharedRef<SWidget> UHypermonitorsWindow::RebuildWidget()
{
    using namespace HypermonitorsUi;
    const auto TitleBar = Surface(
        SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(16, 0)[Line(Title(), 18)] +
            SHorizontalBox::Slot().AutoWidth()[SNew(SBox).ToolTipText(NSLOCTEXT("Hypermonitors", "UiClose", "Close")).WidthOverride(54).HeightOverride(42)[Action(FText::FromString(TEXT("×")), [this] { return Close(); })]],
        FSlateColor(Hex(TEXT("3E3E3E"))), FMargin(0));
    const auto Window = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[TitleBar] +
                        SVerticalBox::Slot().AutoHeight()[Surface(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Body()] +
                                                                      SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Footer()],
                                                                  FSlateColor(Panel), FMargin(8))];
    // Shrunk to fit a small screen or a large interface scale.
    SAssignNew(ContentRoot, SBox)[SNew(SOverlay) + SOverlay::Slot()[Surface(SNullWidget::NullWidget, FSlateColor(FLinearColor(0, 0, 0, .38f)), FMargin(0))] +
                                  SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
                                      [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[SNew(SBox).WidthOverride_Lambda([this] { return FOptionalSize(Width()); })[Window]]]];
    return ContentRoot.ToSharedRef();
}

void UHypermonitorsWindow::NativeConstruct()
{
    Super::NativeConstruct();
    SetAllNavigationRules(EUINavigationRule::Wrap, NAME_None); // Tab stays in the window
    // Focus on the window, not a field, so the Use key closes it straight away; click a field to type.
    SetKeyboardFocus();
    if (auto *Server = Remote())
    {
        Server->OnDirectory.AddUObject(this, &UHypermonitorsWindow::OnDirectory);
        Server->OnHistory.AddUObject(this, &UHypermonitorsWindow::OnHistory);
        Server->OnHistoryOf.AddUObject(this, &UHypermonitorsWindow::OnHistoryOf);
    }
    GetWorld()->GetTimerManager().SetTimer(Timer, this, &UHypermonitorsWindow::Poll, WindowPollSeconds, true);
    Poll();
}

void UHypermonitorsWindow::NativeDestruct()
{
    if (auto *Server = Remote())
    {
        Server->OnDirectory.RemoveAll(this);
        Server->OnHistory.RemoveAll(this);
        Server->OnHistoryOf.RemoveAll(this);
    }
    if (UWorld *World = GetWorld())
        World->GetTimerManager().ClearTimer(Timer);
    Super::NativeDestruct();
}

UHypermonitorsRemoteCallObject *UHypermonitorsWindow::Remote() const { return UHypermonitorsRemoteCallObject::Of(GetOwningPlayer()); }

FReply UHypermonitorsWindow::Save() { return Apply() ? Close() : FReply::Handled(); }

// As Hyperbelt and Hyperspawner close their windows: PopWidget is the teardown the game itself uses.
FReply UHypermonitorsWindow::Close()
{
    if (bClosing)
        return FReply::Handled();
    bClosing = true;
    if (auto *Player = GetOwningPlayer())
        if (auto *HUD = Cast<AFGHUD>(Player->GetHUD()))
            if (auto *GameUI = HUD->GetGameUI())
                GameUI->PopWidget(this);
    SetVisibility(ESlateVisibility::Collapsed);
    if (ContentRoot)
        ContentRoot->SetContent(SNullWidget::NullWidget);
    RemoveFromParent();
    return FReply::Handled();
}

FReply UHypermonitorsWindow::Swap(TSubclassOf<UHypermonitorsWindow> To)
{
    const APlayerController *Player = GetOwningPlayer();
    // Once this one is out of the game's list of windows.
    GetWorld()->GetTimerManager().SetTimerForNextTick([HUD = TWeakObjectPtr<AFGHUD>(Player ? Cast<AFGHUD>(Player->GetHUD()) : nullptr), To, On = TWeakObjectPtr<UObject>(mInteractObject)] {
        if (HUD.IsValid() && On.IsValid())
            HUD->OpenInteractUI(To, On.Get());
    });
    return Close();
}

FReply UHypermonitorsWindow::NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Key)
{
    // Preview runs before a text field can swallow Escape.
    const FKey Pressed = Key.GetKey();
    if (Pressed == EKeys::Escape)
        return Close();
    // The Use key closes too, matched by name as the game's prompts show it. Not while typing, where it's a letter, and not on
    // repeat, so holding the press that opened the window doesn't shut it.
    if (!Key.IsRepeat() && !IsTyping() && UFGInputLibrary::GetAbbreviatedKeyName(Pressed).EqualTo(WindowUseKey(GetOwningPlayer())))
        return Close();
    if (Pressed == EKeys::Tab) // the game leaves it out of its menus too
        return FReply::Handled().SetNavigation(Key.IsShiftDown() ? EUINavigation::Previous : EUINavigation::Next, ENavigationGenesis::Keyboard);
    return Super::NativeOnPreviewKeyDown(Geometry, Key);
}

FReply UHypermonitorsWindow::NativeOnKeyDown(const FGeometry &Geometry, const FKeyEvent &Key)
{
    if (Key.GetKey() == EKeys::Escape)
        return Close();
    // What a field left over must not reach the game behind it.
    return IsTyping() ? FReply::Handled() : Super::NativeOnKeyDown(Geometry, Key);
}

void UHypermonitorsWindow::OnEscapePressed_Implementation() { Close(); }

void UHypermonitorsWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    ContentRoot.Reset();
    Networks.Reset();
}

TSharedRef<SWidget> UHypermonitorsWindow::Field(const TAttribute<FText> &Caption, TSharedPtr<SEditableTextBox> &Box, const FString &Value, const TAttribute<FText> &Hint, int32 MaxLength)
{
    return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)[WindowLabel(Caption)] +
           SVerticalBox::Slot().AutoHeight()[SAssignNew(Box, SEditableTextBox)
                                                 .Style(&HypermonitorsUi::InputStyle())
                                                 .Text(FText::FromString(Value))
                                                 .HintText(Hint)
                                                 .MaximumLength(MaxLength)
                                                 .SelectAllTextWhenFocused(true)
                                                 .ClearKeyboardFocusOnCommit(false) // or Esc no longer reaches the window
                                                 .OnTextChanged_Lambda([&Box](const FText &) {
                                                     if (Box && Box->HasError())
                                                         Box->SetError(FText::GetEmpty());
                                                 })
                                                 .OnTextCommitted_Lambda([this](const FText &, ETextCommit::Type Type) {
                                                     if (Type == ETextCommit::OnEnter)
                                                         Save();
                                                 })];
}

TSharedRef<SWidget> UHypermonitorsWindow::NetworkButtons()
{
    return SNew(SBox).MaxDesiredHeight(76)[SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll) + SScrollBox::Slot()[SAssignNew(Networks, SWrapBox).UseAllottedSize(true)]];
}

void UHypermonitorsWindow::FillNetworks(const FString &Also, TFunction<void(const FString &)> Pick, TFunction<bool(const FString &)> IsPicked)
{
    if (!Networks)
        return;
    // FString compares without case, as networks do. The default one, "", sorts first.
    TArray<FString> Names = {FString()};
    Names.AddUnique(Also);
    if (const auto *Server = Remote())
        for (const FHypermonitorsRow &Row : Server->Directory)
            Names.AddUnique(Row.Network);
    Names.Sort();
    Networks->ClearChildren();
    for (const FString &Name : Names)
        Networks->AddSlot().Padding(0, 0, 6, 6)[HypermonitorsUi::Action(
            HypermonitorsText::NetworkName(Name),
            [Pick, Name] {
                Pick(Name);
                return FReply::Handled();
            },
            [IsPicked, Name] { return IsPicked(Name); })];
}

// --- The sensor's window ---------------------------------------------------------------------------------------------

TSharedRef<SWidget> UHypermonitorsSensorWindow::Body()
{
    using namespace HypermonitorsUi;
    // Weak: the text below is read every frame, and someone else can dismantle the sensor while the window is open.
    const TWeakObjectPtr<AHypermonitorsSensor> Sensor = Cast<AHypermonitorsSensor>(mInteractObject);
    const auto Read = [Sensor] { return Sensor.IsValid() ? Sensor->GetReading() : FHypermonitorsReading(); };
    const FHypermonitorsSensorSettings Now = Sensor.IsValid() ? Sensor->GetSettings() : FHypermonitorsSensorSettings();

    const auto Live = WindowLive([Sensor, Read] { return HypermonitorsText::Name(Sensor.IsValid() ? Sensor->GetSettings().Name : FString(), Read()); }, Read);
    const auto History = WindowHistory(Graph, Read, [Sensor] { return Sensor.IsValid() && (Sensor->GetSettings().AlarmBelow >= 0.f || Sensor->GetSettings().AlarmAbove >= 0.f); }, 120.f);
    const auto WithUnit = [this, Read](const FText &Plain) {
        return TAttribute<FText>::CreateLambda([this, Read, Plain] {
            FHypermonitorsReading Picked = Read();
            Picked.Metric = Metric;
            const FText Unit = HypermonitorsText::Unit(Picked);
            return Unit.IsEmpty() ? Plain : FText::Format(NSLOCTEXT("Hypermonitors", "UiWithUnit", "{0} ({1})"), Plain, Unit);
        });
    };
    // What it shows and how. Its alarms are in the unit of what is picked, so another pick clears them.
    Metric = Read().Kind == EHypermonitorsKind::None ? Now.Metric : Read().Metric; // with nothing attached it isn't known, and stays
    Face = Now.Face;
    const auto Shows = SNew(SWrapBox).UseAllottedSize(true), Faces = SNew(SWrapBox).UseAllottedSize(true);
    for (const EHypermonitorsMetric Each : AHypermonitorsSensor::MetricsOf(Read()))
    {
        FHypermonitorsReading Named = Read();
        Named.Metric = Each;
        Shows->AddSlot().Padding(0, 0, 8, 6)[Action(HypermonitorsText::Metric(Named), [this, Each] {
            if (Metric != Each)
            {
                Metric = Each;
                for (const TSharedPtr<SEditableTextBox> &Box : {BelowField, AboveField})
                    if (Box)
                        Box->SetText(FText::GetEmpty());
            }
            return FReply::Handled();
        }, [this, Each] { return Metric == Each; })];
    }
    for (const auto &[Each, Name] : {TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Reading, NSLOCTEXT("Hypermonitors", "UiFaceReading", "Reading")),
                                     TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Graph, NSLOCTEXT("Hypermonitors", "UiFaceGraph", "Graph")),
                                     TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Sign, NSLOCTEXT("Hypermonitors", "UiFaceSign", "Big number"))})
        Faces->AddSlot().Padding(0, 0, 8, 6)[Action(Name, [this, Each] {
            Face = Each;
            return FReply::Handled();
        }, [this, Each] { return Face == Each; })];
    const FText Off = NSLOCTEXT("Hypermonitors", "UiAlarmOff", "Off");
    const auto Fields =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 14, 0)
                 [Field(NSLOCTEXT("Hypermonitors", "UiName", "NAME"), NameField, Now.Name, TAttribute<FText>::CreateLambda([Read] { return HypermonitorsText::Name(FString(), Read()); }),
                        FHypermonitorsSensorSettings::MaxName)] +
             SHorizontalBox::Slot().FillWidth(1)[Field(NSLOCTEXT("Hypermonitors", "UiNetwork", "NETWORK"), NetworkField, Now.Network, HypermonitorsText::NetworkName(FString()),
                                                       FHypermonitorsSensorSettings::MaxNetwork)]] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 6)[NetworkButtons()] +
        SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().FillWidth(3).Padding(0, 0, 14, 0)
                 [SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiMetric", "SHOWS"))] + SVerticalBox::Slot().AutoHeight()[Shows]] +
             SHorizontalBox::Slot().FillWidth(2)
                 [SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiFace", "DISPLAY"))] +
                  SVerticalBox::Slot().AutoHeight()[Faces]]] +
        SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 14, 0)
                 [Field(WithUnit(NSLOCTEXT("Hypermonitors", "UiAlarmBelow", "ALARM BELOW")), BelowField, TypedAmount(Now.AlarmBelow), Off, 16)] +
             SHorizontalBox::Slot().FillWidth(1)[Field(WithUnit(NSLOCTEXT("Hypermonitors", "UiAlarmAbove", "ALARM ABOVE")), AboveField, TypedAmount(Now.AlarmAbove), Off, 16)]] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
            [Text(NSLOCTEXT("Hypermonitors", "UiSensorHint", "Screens list the sensors of their network. In alarm, the sensor and its rows turn red. Leave an alarm blank to turn it off."), 12, TextMuted)];
    OnDirectory(); // the default network and its own, until the list arrives
    bListed = false;
    return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Live] + SVerticalBox::Slot().AutoHeight().Padding(0, 8)[History] +
           SVerticalBox::Slot().AutoHeight()[Surface(Fields, FSlateColor(PanelRaised), FMargin(20, 14))];
}

FString UHypermonitorsSensorWindow::TypedNetwork() const
{
    const FString Typed = NetworkField ? NetworkField->GetText().ToString().TrimStartAndEnd() : FString();
    return Typed == HypermonitorsText::NetworkName(FString()).ToString() ? FString() : Typed;
}

void UHypermonitorsSensorWindow::Poll()
{
    auto *Server = Remote();
    auto *Sensor = Cast<AHypermonitorsSensor>(mInteractObject);
    if (!Server || !Sensor)
        return;
    Server->Server_RequestHistory(Sensor);
    if (!bListed) // once: only the networks' names are used
        Server->Server_RequestDirectory();
}

void UHypermonitorsSensorWindow::OnDirectory()
{
    bListed = true;
    const auto *Sensor = Cast<AHypermonitorsSensor>(mInteractObject);
    FillNetworks(
        Sensor ? Sensor->GetSettings().Network : FString(),
        [this](const FString &Network) {
            if (NetworkField)
                NetworkField->SetText(FText::FromString(Network));
        },
        [this](const FString &Network) { return TypedNetwork() == Network; });
}

void UHypermonitorsSensorWindow::OnHistory(AHypermonitorsSensor *Sensor, const TArray<float> &History)
{
    if (Graph && Sensor && Sensor == mInteractObject)
        Graph->Show(History, Sensor->GetSettings().AlarmBelow, Sensor->GetSettings().AlarmAbove);
}

bool UHypermonitorsSensorWindow::Apply()
{
    auto *Sensor = Cast<AHypermonitorsSensor>(mInteractObject);
    if (!Sensor || !NameField || !NetworkField || !BelowField || !AboveField)
        return true;
    FHypermonitorsSensorSettings Typed = Sensor->GetSettings();
    Typed.Name = NameField->GetText().ToString();
    Typed.Network = TypedNetwork();
    Typed.Metric = Metric;
    Typed.Face = Face;
    const auto Wrong = [](const TSharedPtr<SEditableTextBox> &Box, const FText &Why) {
        Box->SetError(Why);
        FSlateApplication::Get().SetKeyboardFocus(Box);
        return false;
    };
    const FText NotANumber = NSLOCTEXT("Hypermonitors", "UiNotANumber", "Type a number from 0 up, or leave it blank for no alarm.");
    if (!HypermonitorsUi::ParseAmount(BelowField->GetText().ToString(), Typed.AlarmBelow))
        return Wrong(BelowField, NotANumber);
    if (Typed.AlarmBelow == 0.f && Metric != EHypermonitorsMetric::Change) // a gain can be a loss
        return Wrong(BelowField, NSLOCTEXT("Hypermonitors", "UiBelowZero", "Nothing reads below 0. Type 1 to be warned when it stops or runs empty."));
    if (!HypermonitorsUi::ParseAmount(AboveField->GetText().ToString(), Typed.AlarmAbove))
        return Wrong(AboveField, NotANumber);
    if (Typed.AlarmBelow >= 0.f && Typed.AlarmAbove >= 0.f && Typed.AlarmBelow >= Typed.AlarmAbove)
        return Wrong(AboveField, NSLOCTEXT("Hypermonitors", "UiAlarmsCross", "This has to be higher than the alarm below, or the sensor is always in alarm."));
    if (auto *Server = Remote())
        Server->Server_ConfigureSensor(Sensor, Typed);
    return true;
}

void UHypermonitorsSensorWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    NameField.Reset();
    NetworkField.Reset();
    BelowField.Reset();
    AboveField.Reset();
    Graph.Reset();
}

// --- Windows with a list ---------------------------------------------------------------------------------------------

TSharedRef<SWidget> UHypermonitorsListWindow::SensorList(float Height)
{
    using namespace HypermonitorsUi;
    static const FTableViewStyle ViewStyle = FTableViewStyle().SetBackgroundBrush(FSlateNoResource());
    const auto Note = [this] {
        return !bListed          ? NSLOCTEXT("Hypermonitors", "UiLoading", "Loading the sensors...")
               : All.IsEmpty()   ? NSLOCTEXT("Hypermonitors", "UiNoSensors", "No sensors yet. Build one on a belt, pipe or machine.")
               : Shown.IsEmpty() ? NSLOCTEXT("Hypermonitors", "UiNoMatch", "No sensors here. Try another network or search.")
                                 : FText::GetEmpty();
    };
    const auto Sensors =
        SNew(SOverlay) +
        SOverlay::Slot()[SAssignNew(List, SListView<FItem>)
                             .ListViewStyle(&ViewStyle)
                             .ListItemsSource(&Shown)
                             .SelectionMode(ESelectionMode::None)
                             .IsFocusable(false) // its buttons are
                             .OnGenerateRow_Lambda([this](FItem Item, const TSharedRef<STableViewBase> &Owner) { return MakeRow(Item, Owner); })] +
        SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([Note] { return Note(); }).Font(Font(14)).ColorAndOpacity(TextMuted).Visibility(EVisibility::HitTestInvisible)];
    return SNew(SVerticalBox) +
           SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[SAssignNew(SearchField, SEditableTextBox)
                                                                     .Style(&InputStyle())
                                                                     .HintText(NSLOCTEXT("Hypermonitors", "UiSearch", "Search sensors"))
                                                                     .ClearKeyboardFocusOnCommit(false)
                                                                     .OnTextChanged_Lambda([this](const FText &) { Fill(); })] +
           SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(Height)[Surface(Sensors, FSlateColor(Well), FMargin(4))]];
}

void UHypermonitorsListWindow::Poll()
{
    // One question at a time: a big list on a slow connection takes longer than a poll.
    auto *Server = Remote();
    if (!Server || bAsked)
        return;
    bAsked = true;
    Server->Server_RequestDirectory();
}

void UHypermonitorsListWindow::OnDirectory()
{
    bAsked = false;
    TMap<int32, FItem> Known;
    for (const FItem &Item : All)
        Known.Add(Item->Id, Item);
    bool bChanged = !bListed;
    bListed = true;
    All.Reset();
    if (const auto *Server = Remote())
        for (const FHypermonitorsRow &Row : Server->Directory)
        {
            FItem Item = Known.FindRef(Row.Id);
            bChanged |= !Item || Item->Network != Row.Network || Item->Name != Row.Name;
            if (!Item)
                Item = MakeShared<FHypermonitorsRow>();
            *Item = Row; // the row's texts read it
            All.Add(Item);
        }
    OnListed(bChanged || All.Num() != Known.Num());
}

bool UHypermonitorsListWindow::IsFound(const FHypermonitorsRow &Row) const
{
    const FString Search = SearchField ? SearchField->GetText().ToString().TrimStartAndEnd() : FString();
    return Search.IsEmpty() || HypermonitorsText::Name(Row.Name, Row.Reading).ToString().Contains(Search) || HypermonitorsText::NetworkName(Row.Network).ToString().Contains(Search);
}

void UHypermonitorsListWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    SearchField.Reset();
    List.Reset();
}

// --- The screen's window ---------------------------------------------------------------------------------------------

TSharedRef<SWidget> UHypermonitorsScreenWindow::Body()
{
    using namespace HypermonitorsUi;
    FHypermonitorsShown Now;
    Get(Now);
    Edited = Now.Settings;
    Picked = Now.Picked;
    Most = Now.Most;
    const auto Fields =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().FillWidth(1)[Field(NSLOCTEXT("Hypermonitors", "UiTitle", "TITLE"), TitleField, Edited.Title, TAttribute<FText>::CreateLambda([this] {
                                                    return Edited.bAllNetworks ? AllNetworks() : HypermonitorsText::NetworkName(Edited.Network);
                                                }),
                                                FHypermonitorsSensorSettings::MaxName)] +
             SHorizontalBox::Slot().AutoWidth()
                 [SNew(SBox).WidthOverride(154).Padding(FMargin(14, 0, 0, 0)).Visibility_Lambda([this] { return IsBoard() || !HasTotals() ? EVisibility::Collapsed : EVisibility::Visible; })
                      [Field(NSLOCTEXT("Hypermonitors", "UiPerPage", "PER PAGE"), PerPageField, Edited.PerPage ? FString::FromInt(Edited.PerPage) : FString(),
                             NSLOCTEXT("Hypermonitors", "UiLayoutAuto", "Automatic"), 3)]] +
             SHorizontalBox::Slot().AutoWidth()
                 [SNew(SBox).WidthOverride(194).Padding(FMargin(14, 0, 0, 0))
                      [Field(NSLOCTEXT("Hypermonitors", "UiPageSeconds", "SECONDS PER PAGE"), SecondsField, FString::FromInt(Edited.PageSeconds),
                             FText::AsNumber(FHypermonitorsScreenSettings::DefaultPageSeconds), 3)]]] +
        SVerticalBox::Slot().AutoHeight()[SNew(SVerticalBox).Visibility_Lambda([this] { return IsBoard() ? EVisibility::Collapsed : EVisibility::Visible; }) +
        SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 5)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiShows", "SHOWS THE SENSORS OF"))] +
        SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) +
                                          SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 0, 14, 0)[Action(
                                              AllNetworks(),
                                              [this] {
                                                  Edited.bAllNetworks = true;
                                                  Fill();
                                                  return FReply::Handled();
                                              },
                                              [this] { return Edited.bAllNetworks; })] +
                                          SHorizontalBox::Slot().FillWidth(1)[NetworkButtons()]]] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                 [WindowOption(NSLOCTEXT("Hypermonitors", "UiOptionAlarms", "Alarms first"), [this] { return Edited.bAlarmsFirst; }, [this] { Edited.bAlarmsFirst = !Edited.bAlarmsFirst; })] +
             SHorizontalBox::Slot().AutoWidth()
                 [SNew(SBox).Visibility_Lambda([this] { return IsBoard() || !HasTotals() ? EVisibility::Collapsed : EVisibility::Visible; })[WindowOption(NSLOCTEXT("Hypermonitors", "UiOptionTotals", "Totals at the bottom"), [this] { return Edited.bTotals; }, [this] { Edited.bTotals = !Edited.bTotals; })]]];
    const auto Layouts = SNew(SHorizontalBox);
    for (const TPair<EHypermonitorsLayout, FText> &Each : {TPair<EHypermonitorsLayout, FText>(EHypermonitorsLayout::Auto, NSLOCTEXT("Hypermonitors", "UiLayoutAuto", "Automatic")),
                                                           TPair<EHypermonitorsLayout, FText>(EHypermonitorsLayout::OneColumn, NSLOCTEXT("Hypermonitors", "UiLayoutOne", "One column")),
                                                           TPair<EHypermonitorsLayout, FText>(EHypermonitorsLayout::TwoColumns, NSLOCTEXT("Hypermonitors", "UiLayoutTwo", "Two columns")),
                                                           TPair<EHypermonitorsLayout, FText>(EHypermonitorsLayout::Tiles, NSLOCTEXT("Hypermonitors", "UiLayoutTiles", "Tiles")),
                                                           TPair<EHypermonitorsLayout, FText>(EHypermonitorsLayout::Board, NSLOCTEXT("Hypermonitors", "UiLayoutBoard", "Board"))})
        Layouts->AddSlot().AutoWidth().Padding(0, 0, 8, 0)[Action(
            Each.Value,
            [this, Layout = Each.Key] {
                const bool bWas = IsBoard();
                Edited.Layout = Layout;
                if (bWas != IsBoard())
                    ShowLower();
                if (!bWas && IsBoard() && Board->GetTiles().IsEmpty())
                    Arrange(); // something to start from
                return FReply::Handled();
            },
            [this, Layout = Each.Key] { return Edited.Layout == Layout; })];
    Fields->AddSlot().AutoHeight().Padding(0, 12, 0, 5)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiLayout", "LAYOUT"))];
    Fields->AddSlot().AutoHeight()[Layouts];
    const auto Sorts = SNew(SHorizontalBox);
    for (const TPair<EHypermonitorsSort, TAttribute<FText>> &Each :
         {TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Name, TAttribute<FText>::CreateLambda([this] {
              return Picked.IsEmpty() || IsBoard() ? NSLOCTEXT("Hypermonitors", "UiSortName", "Name") : NSLOCTEXT("Hypermonitors", "UiSortPicked", "As picked");
          })),
          TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Type, NSLOCTEXT("Hypermonitors", "UiSortType", "Type")),
          TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Highest, NSLOCTEXT("Hypermonitors", "UiSortHighest", "Highest")),
          TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Lowest, NSLOCTEXT("Hypermonitors", "UiSortLowest", "Lowest")),
          TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Fullest, NSLOCTEXT("Hypermonitors", "UiSortFullest", "Fullest")),
          TPair<EHypermonitorsSort, TAttribute<FText>>(EHypermonitorsSort::Emptiest, NSLOCTEXT("Hypermonitors", "UiSortEmptiest", "Emptiest"))})
        Sorts->AddSlot().AutoWidth().Padding(0, 0, 8, 0)[Action(
            Each.Value,
            [this, Sort = Each.Key] {
                Edited.Sort = Sort;
                return FReply::Handled();
            },
            [this, Sort = Each.Key] { return Edited.Sort == Sort; })];
    Fields->AddSlot().AutoHeight().Padding(0, 12, 0, 5)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiSort", "ORDER"))];
    Fields->AddSlot().AutoHeight()[Sorts];
    SAssignNew(Board, SHypermonitorsBoard)
        .Tiles(Now.Tiles)
        .Grid(Now.Grid)
        .Area(Now.Area)
        .Width(float(FMath::Min(860., 440. * Now.Area.X / Now.Area.Y)))
        .OnSelected(FSimpleDelegate::CreateUObject(this, &UHypermonitorsScreenWindow::ShowSelected));
    SAssignNew(Lower, SBox);
    ShowLower();
    OnDirectory(); // the last known list, until the new one arrives
    bListed = !All.IsEmpty();
    return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Surface(Fields, FSlateColor(PanelRaised), FMargin(20, 14))] +
           SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Lower.ToSharedRef()];
}

bool UHypermonitorsScreenWindow::Get(FHypermonitorsShown &Out) const
{
    const auto *Screen = Cast<AHypermonitorsScreen>(mInteractObject);
    if (!Screen)
        return false;
    // A face is as big as the model less its frame.
    const FVector2D SizeCm = Screen->Size - FVector2D(20., 20.);
    Out = {Screen->GetSettings(), Screen->GetPicked(), Screen->GetTiles(), Screen->GetRows(), Screen->Grid, FHypermonitorsFaces::BoardArea(SizeCm * FHypermonitorsFaces::PixelsPerCm(SizeCm)),
           AHypermonitorsScreen::MaxPicked};
    return true;
}

void UHypermonitorsScreenWindow::Send(const FHypermonitorsScreenSettings &Settings, const TArray<int32> &NewPicked, const TArray<FHypermonitorsTile> &Tiles)
{
    if (auto *Server = Remote())
        Server->Server_ConfigureScreen(Cast<AHypermonitorsScreen>(mInteractObject), Settings, NewPicked, Tiles);
}

void UHypermonitorsScreenWindow::ShowLower()
{
    Lower->SetContent(SNullWidget::NullWidget); // the board is in one place at a time
    Lower->SetContent(IsBoard() ? BoardEditor() : Picker());
    Fill();
    ShowBoardRows();
}

TSharedRef<SWidget> UHypermonitorsScreenWindow::Picker()
{
    using namespace HypermonitorsUi;
    return Surface(
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Line(TAttribute<FText>::CreateLambda([this] {
            if (Picked.IsEmpty() ? !HasTotals() && Shown.Num() > Most : // a screen shows all of a network, the Handheld Monitor doesn't
                    Picked.Num() >= Most)
                return FText::Format(NSLOCTEXT("Hypermonitors", "UiPickMost", "A screen shows at most {0} sensors. Pick the ones you want, or use more networks and screens."),
                                     Most);
            return Picked.IsEmpty() ? NSLOCTEXT("Hypermonitors", "UiPickNone", "Nothing picked: the screen shows all the sensors of its network. Click sensors to show only those.")
                                    : FText::Format(NSLOCTEXT("Hypermonitors", "UiPickSome", "The screen shows only the {0} picked {0}|plural(one=sensor,other=sensors)."), Picked.Num());
        }), 13)] +
            SVerticalBox::Slot().AutoHeight()[SensorList(260.f)],
        FSlateColor(PanelRaised), FMargin(20, 14));
}

TSharedRef<SWidget> UHypermonitorsScreenWindow::BoardEditor()
{
    using namespace HypermonitorsUi;
    const auto Button = [](const FText &Name, TFunction<void()> Do) {
        return SNew(SBox).Padding(FMargin(8, 0, 0, 0))[Action(Name, [Do] {
            Do();
            return FReply::Handled();
        })];
    };
    const auto Piece = [this](const FText &Name, EHypermonitorsTile Kind) {
        FHypermonitorsTile Tile;
        Tile.Kind = Kind;
        Tile.Text = Kind == EHypermonitorsTile::Heading || Edited.bAllNetworks ? FString() : Edited.Network;
        return SNew(SHypermonitorsPiece).Tile(Tile).OnClicked_Lambda([this, Tile] { Board->Add(Tile); })[Line(Name, 14)];
    };
    const auto Left =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock).Font(Font(12, true)).OverflowPolicy(ETextOverflowPolicy::Ellipsis).Text_Lambda([this] {
                 return Board->IsFull() ? NSLOCTEXT("Hypermonitors", "UiBoardFull", "NO ROOM LEFT: MAKE SOMETHING SMALLER, OR REMOVE IT")
                                        : NSLOCTEXT("Hypermonitors", "UiBoardHint", "THE SCREEN: DRAG TO MOVE, DRAG A CORNER TO RESIZE");
             }).ColorAndOpacity_Lambda([this] { return FSlateColor(Board->IsFull() ? Amber : TextMuted); })] +
             SHorizontalBox::Slot().AutoWidth()[Button(NSLOCTEXT("Hypermonitors", "UiArrange", "Arrange for me"), [this] { Arrange(); })] +
             SHorizontalBox::Slot().AutoWidth()[SNew(SBox).IsEnabled_Lambda([this] { return Board->CanUndo(); })[Button(NSLOCTEXT("Hypermonitors", "UiUndo", "Undo"), [this] { Board->Undo(); })]] +
             SHorizontalBox::Slot().AutoWidth()[Button(NSLOCTEXT("Hypermonitors", "UiClear", "Clear"), [this] {
                 if (Board->GetTiles().Num())
                     Board->Replace({});
             })]] +
        SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Board.ToSharedRef()] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[SNew(SBox).MinDesiredHeight(56)[Surface(SAssignNew(Inspector, SBox).VAlign(VAlign_Center), FSlateColor(Panel), FMargin(14, 8))]];
    const auto Right =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[WindowLabel(NSLOCTEXT("Hypermonitors", "UiBoardAdd", "CLICK TO ADD, OR DRAG ONTO THE SCREEN"))] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
            [SNew(SWrapBox).UseAllottedSize(true) +
             SWrapBox::Slot().Padding(0, 0, 8, 6)[Piece(NSLOCTEXT("Hypermonitors", "UiAddHeading", "+ Heading"), EHypermonitorsTile::Heading)] +
             SWrapBox::Slot().Padding(0, 0, 8, 6)[Piece(NSLOCTEXT("Hypermonitors", "UiAddList", "+ Network list"), EHypermonitorsTile::List)] +
             SWrapBox::Slot().Padding(0, 0, 8, 6)[Piece(NSLOCTEXT("Hypermonitors", "UiAddTotals", "+ Totals"), EHypermonitorsTile::Totals)]] +
        SVerticalBox::Slot().AutoHeight()[SensorList(420.f)];
    ShowSelected();
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Surface(Left, FSlateColor(PanelRaised), FMargin(18, 14))] +
           SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[SNew(SBox).WidthOverride(410)[Surface(Right, FSlateColor(PanelRaised), FMargin(14))]];
}

void UHypermonitorsScreenWindow::ShowSelected()
{
    using namespace HypermonitorsUi;
    if (!Inspector || !Board)
        return;
    HeadingField.Reset();
    const FHypermonitorsTile *Tile = Board->GetSelected();
    if (!Tile)
    {
        Inspector->SetContent(Line(NSLOCTEXT("Hypermonitors", "UiBoardSelect", "Click something on the screen to change its look or remove it."), 14, TextMuted));
        return;
    }
    const auto Across = SNew(SHorizontalBox);
    const auto Choice = [&Across](const FText &Name, TFunction<void()> Do, TFunction<bool()> Is) {
        Across->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[Action(
            Name,
            [Do] {
                Do();
                return FReply::Handled();
            },
            Is)];
    };
    if (Tile->Kind == EHypermonitorsTile::Heading)
        Across->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 14, 0)[SAssignNew(HeadingField, SEditableTextBox)
                                                                                     .Style(&InputStyle())
                                                                                     .Text(FText::FromString(Tile->Text))
                                                                                     .HintText(NSLOCTEXT("Hypermonitors", "UiHeading", "Heading"))
                                                                                     .MaximumLength(FHypermonitorsSensorSettings::MaxName)
                                                                                     .ClearKeyboardFocusOnCommit(false)
                                                                                     .OnTextChanged_Lambda([this](const FText &Typed) {
                                                                                         Board->Edit([&Typed](FHypermonitorsTile &Of) { Of.Text = Typed.ToString(); }, true);
                                                                                     })];
    else if (Tile->Kind == EHypermonitorsTile::Sensor)
    {
        const FItem *Item = All.FindByPredicate([Tile](const FItem &Each) { return Each->Id == Tile->Id; });
        Across->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 14, 0)[Line(Item ? HypermonitorsText::Name((*Item)->Name, (*Item)->Reading) : FText::GetEmpty(), 16, Orange, true)];
        Choice(NSLOCTEXT("Hypermonitors", "UiLookOwn", "As on its monitor"), [this] { Board->Edit([](FHypermonitorsTile &Of) { Of.bOwnLook = false; }); },
               [this] { return Board->GetSelected() && !Board->GetSelected()->bOwnLook; });
        for (const TPair<EHypermonitorsFace, FText> &Each : {TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Reading, NSLOCTEXT("Hypermonitors", "UiFaceReading", "Reading")),
                                                             TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Graph, NSLOCTEXT("Hypermonitors", "UiFaceGraph", "Graph")),
                                                             TPair<EHypermonitorsFace, FText>(EHypermonitorsFace::Sign, NSLOCTEXT("Hypermonitors", "UiFaceSign", "Big number"))})
            Choice(
                Each.Value,
                [this, Look = Each.Key] {
                    Board->Edit([Look](FHypermonitorsTile &Of) {
                        Of.bOwnLook = true;
                        Of.Look = Look;
                    });
                },
                [this, Look = Each.Key] { return Board->GetSelected() && Board->GetSelected()->bOwnLook && Board->GetSelected()->Look == Look; });
    }
    else
    {
        // Whose list or totals.
        TArray<FString> Names = {FString()};
        Names.AddUnique(Tile->Text.TrimEnd());
        for (const FItem &Item : All)
            Names.AddUnique(Item->Network);
        Names.Sort();
        const auto Wrap = SNew(SWrapBox).UseAllottedSize(true);
        for (const FString &Name : Names)
            Wrap->AddSlot().Padding(0, 0, 6, 6)[Action(
                HypermonitorsText::NetworkName(Name),
                [this, Name] {
                    Board->Edit([&Name](FHypermonitorsTile &Of) { Of.Text = Name; });
                    return FReply::Handled();
                },
                [this, Name] { return Board->GetSelected() && Board->GetSelected()->Text.TrimEnd() == Name; })];
        Across->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 14, 0)[SNew(SBox).MaxDesiredHeight(76)[SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll) + SScrollBox::Slot()[Wrap]]];
    }
    Choice(NSLOCTEXT("Hypermonitors", "UiRemove", "Remove"), [this] { Board->RemoveSelected(); }, nullptr);
    Inspector->SetContent(Across);
}

void UHypermonitorsScreenWindow::ShowBoardRows()
{
    if (!Board || !IsBoard())
        return;
    TArray<FHypermonitorsRow> Rows;
    FHypermonitorsShown Now;
    Get(Now);
    TMap<int32, const FHypermonitorsRow *> Drawn;
    for (const FHypermonitorsRow &Row : Now.Rows)
        Drawn.Add(Row.Id, &Row);
    for (const FItem &Item : All)
    {
        FHypermonitorsRow &Row = Rows.Add_GetRef(*Item);
        if (const auto *Known = Drawn.FindRef(Row.Id))
            Row.History = Known->History;
    }
    Board->ShowRows(MoveTemp(Rows), Edited.bAlarmsFirst);
}

void UHypermonitorsScreenWindow::Arrange()
{
    const TArray<FHypermonitorsTile> &Old = Board->GetTiles();
    const bool bOwn = Old.ContainsByPredicate([](const FHypermonitorsTile &Tile) { return Tile.Kind == EHypermonitorsTile::Sensor; });
    TArray<FHypermonitorsRow> Rows;
    for (const FItem &Item : All)
        if (bOwn ? Board->Has(Item->Id) : Picked.Num() ? Picked.Contains(Item->Id) : Edited.bAllNetworks || Item->Network == Edited.Network)
            Rows.Add(*Item);
    if (Rows.IsEmpty())
        return;
    FHypermonitorsShown Now;
    Get(Now);
    TArray<FHypermonitorsTile> Next = HypermonitorsBoard::Arrange(Rows, Now.Grid);
    for (FHypermonitorsTile &Tile : Next)
        if (const auto *Was = Tile.Kind != EHypermonitorsTile::Sensor ? nullptr : Old.FindByPredicate([&Tile](const FHypermonitorsTile &Each) { return Each.Kind == Tile.Kind && Each.Id == Tile.Id; }))
        {
            Tile.bOwnLook = Was->bOwnLook;
            Tile.Look = Was->Look;
        }
    Board->Replace(MoveTemp(Next));
}

void UHypermonitorsScreenWindow::OnListed(bool bChanged)
{
    ShowBoardRows();
    // Otherwise only values changed, and nothing moves under the player's cursor.
    if (!bChanged)
        return;
    FillNetworks(
        Edited.Network,
        [this](const FString &Network) {
            Edited.bAllNetworks = false;
            Edited.Network = Network;
            Fill();
        },
        [this](const FString &Network) { return !Edited.bAllNetworks && Edited.Network == Network; });
    Fill();
}

void UHypermonitorsScreenWindow::Fill()
{
    if (!List)
        return;
    TArray<FItem> First;
    First.SetNum(Picked.Num());
    TArray<TPair<FString, FItem>> Others;
    for (const FItem &Item : All)
    {
        const FString Name = HypermonitorsText::Name(Item->Name, Item->Reading).ToString();
        if (!IsFound(*Item))
            continue;
        if (const int32 Place = IsBoard() ? INDEX_NONE : Picked.Find(Item->Id); Place != INDEX_NONE)
            First[Place] = Item;
        else if (IsBoard() || Edited.bAllNetworks || Item->Network == Edited.Network)
            Others.Emplace(Name, Item);
    }
    Others.StableSort([](const TPair<FString, FItem> &A, const TPair<FString, FItem> &B) { return A.Key < B.Key; });
    Shown.Reset();
    for (const FItem &Item : First)
        if (Item)
            Shown.Add(Item);
    for (const auto &Other : Others)
        Shown.Add(Other.Value);
    List->RequestListRefresh();
}

void UHypermonitorsScreenWindow::Toggle(int32 Id)
{
    if (IsBoard())
    {
        FHypermonitorsTile Tile;
        Tile.Id = Id;
        if (Board->Has(Id))
            Board->RemoveSensor(Id);
        else
            Board->Add(Tile);
        return;
    }
    // Not refilled: the row stays under the cursor, and its number shows its place.
    if (!Picked.Remove(Id) && Picked.Num() < Most)
        Picked.Add(Id);
}

void UHypermonitorsScreenWindow::Move(FItem Item, int32 By)
{
    const int32 From = Picked.Find(Item->Id);
    if (From == INDEX_NONE || !Picked.IsValidIndex(From + By))
        return;
    Picked.Swap(From, From + By);
    Fill();
    List->RequestScrollIntoView(Item);
}

TSharedRef<ITableRow> UHypermonitorsScreenWindow::MakeRow(FItem Item, const TSharedRef<STableViewBase> &Owner)
{
    using namespace HypermonitorsUi;
    const int32 Id = Item->Id;
    const auto IsPicked = [this, Id] { return IsBoard() ? Board->Has(Id) : Picked.Contains(Id); };
    const auto Arrow = [this, Item, IsPicked](const FText &Name, int32 By) {
        return SNew(SBox).Padding(FMargin(4, 0, 0, 0)).Visibility_Lambda([this, IsPicked] { return IsPicked() && !IsBoard() && Edited.Sort == EHypermonitorsSort::Name ? EVisibility::Visible : EVisibility::Collapsed; })[Action(Name, [this, Item, By] {
            Move(Item, By);
            return FReply::Handled();
        })];
    };
    // Its place on the screen; and its network, where that isn't the one chosen above.
    const auto Texts =
        SNew(SHorizontalBox) +
        SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[WindowPlace(IsPicked, [this, Id] { return IsBoard() ? int32(INDEX_NONE) : Picked.Find(Id); })] +
        SHorizontalBox::Slot().FillWidth(1)[WindowRow(Item, [this, Item] {
            return IsBoard() || Edited.bAllNetworks || Item->Network != Edited.Network ? HypermonitorsText::NetworkName(Item->Network) : FText::GetEmpty();
        })];
    const auto Click = [this, Id] { Toggle(Id); };
    TSharedRef<SWidget> Main = SNullWidget::NullWidget;
    if (IsBoard())
    {
        FHypermonitorsTile Tile;
        Tile.Id = Id;
        Main = SNew(SHypermonitorsPiece).Tile(Tile).OnClicked_Lambda(Click)[Texts];
    }
    else
        Main = SNew(SHypermonitorsButton).ButtonStyle(&ButtonStyle()).ButtonColorAndOpacity(ButtonGrey).ContentPadding(FMargin(4, 2)).VAlign(VAlign_Center).OnClicked_Lambda([Click] {
            Click();
            return FReply::Handled();
        })[Texts];
    return SNew(STableRow<FItem>, Owner)
        .Style(&WindowRowStyle())
        .Padding(FMargin(0, 0, 0, 2))
        .ShowSelection(false)
            [SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Main] +
             SHorizontalBox::Slot().AutoWidth()[Arrow(NSLOCTEXT("Hypermonitors", "UiUp", "Up"), -1)] +
             SHorizontalBox::Slot().AutoWidth()[Arrow(NSLOCTEXT("Hypermonitors", "UiDown", "Down"), 1)]];
}

bool UHypermonitorsScreenWindow::Apply()
{
    FHypermonitorsShown Now;
    if (!Get(Now) || !TitleField || !PerPageField || !SecondsField)
        return true;
    Edited.Title = TitleField->GetText().ToString();
    struct FTyped
    {
        TSharedPtr<SEditableTextBox> Box;
        int32 *Number;
        int32 Blank;
    };
    for (const auto &[Box, Number, Blank] : {FTyped{PerPageField, &Edited.PerPage, 0}, FTyped{SecondsField, &Edited.PageSeconds, FHypermonitorsScreenSettings::DefaultPageSeconds}})
    {
        float Typed = -1.f;
        if (!HypermonitorsUi::ParseAmount(Box->GetText().ToString(), Typed))
        {
            if (Box == PerPageField && IsBoard()) // hidden: keep the old number
                continue;
            Box->SetError(NSLOCTEXT("Hypermonitors", "UiNotAPage", "Type a number, or leave it blank."));
            FSlateApplication::Get().SetKeyboardFocus(Box);
            return false;
        }
        *Number = Typed < 0.f ? Blank : FMath::RoundToInt32(Typed);
    }
    Send(Edited, Picked, Board ? Board->GetTiles() : Now.Tiles);
    return true;
}

void UHypermonitorsScreenWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    TitleField.Reset();
    PerPageField.Reset();
    SecondsField.Reset();
    HeadingField.Reset();
    Board.Reset();
    Lower.Reset();
    Inspector.Reset();
}

// --- The Handheld Monitor's windows ----------------------------------------------------------------------------------

FText UHypermonitorsDashboardWindow::Title() const { return UFGItemDescriptor::GetItemName(UHypermonitorsHandheldDescriptor::StaticClass()); }

bool UHypermonitorsDashboardWindow::Get(FHypermonitorsShown &Out) const
{
    const auto *Handheld = Cast<AHypermonitorsHandheld>(mInteractObject);
    if (!Handheld)
        return false;
    Out = {Handheld->GetSettings(), Handheld->GetPicked(), Handheld->GetTiles(), Handheld->GetRows(), AHypermonitorsHandheld::Grid, FHypermonitorsFaces::HandheldArea, AHypermonitorsHandheld::MaxRows};
    return true;
}

void UHypermonitorsDashboardWindow::Send(const FHypermonitorsScreenSettings &Settings, const TArray<int32> &NewPicked, const TArray<FHypermonitorsTile> &Tiles)
{
    if (auto *Server = Remote())
        Server->Server_ConfigureHandheld(Settings, NewPicked, Tiles);
}

TSharedRef<SWidget> UHypermonitorsDashboardWindow::Footer()
{
    using namespace HypermonitorsUi;
    // Saves first: nobody expects a look at a graph to undo their layout.
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Super::Footer()] +
           SHorizontalBox::Slot().AutoWidth()[Surface(Action(NSLOCTEXT("Hypermonitors", "UiToGraphs", "Sensors and graphs"), [this] {
                                                          return Apply() ? Swap(UHypermonitorsHandheldWindow::StaticClass()) : FReply::Handled();
                                                      }),
                                                      FSlateColor(PanelRaised), FMargin(0, 10, 14, 10))];
}

FText UHypermonitorsHandheldWindow::Title() const { return UFGItemDescriptor::GetItemName(UHypermonitorsHandheldDescriptor::StaticClass()); }

TSharedRef<SWidget> UHypermonitorsHandheldWindow::Footer()
{
    using namespace HypermonitorsUi;
    return Surface(SNew(SHorizontalBox) +
                       SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                           [Line(FText::Format(NSLOCTEXT("Hypermonitors", "UiHandheldFooter", "{0} or Esc closes. Pinned sensors show on the device in your hand, up to {1}."), WindowUseKey(GetOwningPlayer()),
                                               AHypermonitorsHandheld::MaxRows),
                                 12, TextMuted)] +
                       SHorizontalBox::Slot().AutoWidth()[Action(NSLOCTEXT("Hypermonitors", "UiDashboard", "Dashboard"), [this] { return Swap(UHypermonitorsDashboardWindow::StaticClass()); })],
                   FSlateColor(PanelRaised), FMargin(14, 10));
}

TSharedRef<SWidget> UHypermonitorsHandheldWindow::Body()
{
    using namespace HypermonitorsUi;
    if (const auto *Handheld = Cast<AHypermonitorsHandheld>(mInteractObject))
        Pinned = Handheld->GetPinned();
    bPinnedOnly = !Pinned.IsEmpty();
    const auto Button = [](const TAttribute<FText> &Name, TFunction<void()> Do, TFunction<bool()> Is = nullptr) {
        return SNew(SBox).Padding(FMargin(0, 0, 6, 6))[Action(
            Name,
            [Do] {
                Do();
                return FReply::Handled();
            },
            Is)];
    };
    const auto Left =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
            [SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Button(
                                        TAttribute<FText>::CreateLambda([this] { return FText::Format(NSLOCTEXT("Hypermonitors", "UiPinnedCount", "Pinned ({0})"), Pinned.Num()); }),
                                        [this] {
                                            bPinnedOnly = true;
                                            Fill();
                                        },
                                        [this] { return bPinnedOnly; })] +
             SHorizontalBox::Slot().AutoWidth()[Button(
                 AllNetworks(),
                 [this] {
                     bPinnedOnly = false;
                     bAllNetworks = true;
                     Fill();
                 },
                 [this] { return !bPinnedOnly && bAllNetworks; })] +
             SHorizontalBox::Slot().FillWidth(1)[NetworkButtons()]] +
        SVerticalBox::Slot().AutoHeight()[SensorList(500.f)];

    const auto Read = [this] { return Selected ? Selected->Reading : FHypermonitorsReading(); };
    const auto IsPinned = [this] { return Selected && Pinned.Contains(Selected->Id); };
    const auto Right =
        SNew(SVerticalBox) +
        SVerticalBox::Slot().AutoHeight()[WindowLive([this, Read] { return HypermonitorsText::Name(Selected ? Selected->Name : FString(), Read()); }, Read)] +
        SVerticalBox::Slot().AutoHeight().Padding(0, 8)[WindowHistory(Graph, Read, [this] { return Below >= 0.f || Above >= 0.f; }, 300.f)] +
        SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Button(
                                        TAttribute<FText>::CreateLambda([IsPinned] { return IsPinned() ? NSLOCTEXT("Hypermonitors", "UiUnpin", "Unpin") : NSLOCTEXT("Hypermonitors", "UiPin", "Pin to the device"); }),
                                        [this] {
                                            if (Selected)
                                                Toggle(Selected->Id);
                                        },
                                        [IsPinned] { return !IsPinned(); })] +
             SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)
                 [Line(TAttribute<FText>::CreateLambda([this] { return Selected ? HypermonitorsText::NetworkName(Selected->Network) : FText::GetEmpty(); }), 13, TextMuted)]];
    OnDirectory(); // the last known list, until the new one arrives
    bListed = !All.IsEmpty();
    return SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Surface(Left, FSlateColor(PanelRaised), FMargin(14))] +
           SHorizontalBox::Slot().FillWidth(1).Padding(8, 0, 0, 0)
               [SNew(SBox).Visibility_Lambda([this] { return Selected ? EVisibility::Visible : EVisibility::Hidden; })[Surface(Right, FSlateColor(PanelRaised), FMargin(14))]];
}

void UHypermonitorsHandheldWindow::Poll()
{
    Super::Poll();
    if (const auto *Handheld = Cast<AHypermonitorsHandheld>(mInteractObject))
        Pinned = Handheld->GetPinned(); // what the server made of it: a full board takes no more
    if (auto *Server = Remote(); Server && Selected)
        Server->Server_RequestHistoryOf(Selected->Id);
}

void UHypermonitorsHandheldWindow::OnListed(bool bChanged)
{
    if (!bChanged)
        return;
    if (Selected && !All.Contains(Selected))
        Selected.Reset();
    FillNetworks(
        Network,
        [this](const FString &Name) {
            bPinnedOnly = bAllNetworks = false;
            Network = Name;
            Fill();
        },
        [this](const FString &Name) { return !bPinnedOnly && !bAllNetworks && Network == Name; });
    Fill();
}

void UHypermonitorsHandheldWindow::Fill()
{
    if (!List)
        return;
    TArray<TPair<FString, FItem>> Found;
    for (const FItem &Item : All)
        if (IsFound(*Item) && (bPinnedOnly ? Pinned.Contains(Item->Id) : bAllNetworks || Item->Network == Network))
            Found.Emplace(HypermonitorsText::Name(Item->Name, Item->Reading).ToString(), Item);
    Found.StableSort([this](const TPair<FString, FItem> &A, const TPair<FString, FItem> &B) {
        if (bPinnedOnly)
            return Pinned.Find(A.Value->Id) < Pinned.Find(B.Value->Id);
        const bool bA = A.Value->Reading.Alarm != EHypermonitorsAlarm::None, bB = B.Value->Reading.Alarm != EHypermonitorsAlarm::None;
        return bA != bB ? bA : A.Key < B.Key;
    });
    Shown.Reset();
    for (const auto &Each : Found)
        Shown.Add(Each.Value);
    if (!Selected && Shown.Num())
        Select(Shown[0]);
    List->RequestListRefresh();
}

void UHypermonitorsHandheldWindow::Select(FItem Item)
{
    if (Selected == Item)
        return;
    Selected = Item;
    Below = Above = -1.f;
    if (Graph)
        Graph->Show({}, Below, Above); // not another sensor's, until its own arrives
    if (auto *Server = Remote())
        Server->Server_RequestHistoryOf(Item->Id);
}

void UHypermonitorsHandheldWindow::OnHistoryOf(int32 Id, const TArray<float> &History, float InBelow, float InAbove)
{
    if (!Graph || !Selected || Selected->Id != Id)
        return;
    Below = InBelow;
    Above = InAbove;
    Graph->Show(History, Below, Above);
}

void UHypermonitorsHandheldWindow::Toggle(int32 Id)
{
    if (!Pinned.Remove(Id))
    {
        if (Pinned.Num() >= AHypermonitorsHandheld::MaxRows)
            return;
        Pinned.Add(Id);
    }
    if (auto *Server = Remote())
        Server->Server_TogglePin(Id);
    if (bPinnedOnly)
        Fill();
}

TSharedRef<ITableRow> UHypermonitorsHandheldWindow::MakeRow(FItem Item, const TSharedRef<STableViewBase> &Owner)
{
    using namespace HypermonitorsUi;
    const int32 Id = Item->Id;
    // The box in front pins; the rest shows it on the right.
    return SNew(STableRow<FItem>, Owner)
        .Style(&WindowRowStyle())
        .Padding(FMargin(0, 0, 0, 2))
        .ShowSelection(false)
            [SNew(SHorizontalBox) +
             SHorizontalBox::Slot().AutoWidth()[SNew(SHypermonitorsButton).ButtonStyle(&ButtonStyle()).ButtonColorAndOpacity(ButtonGrey).ContentPadding(FMargin(6, 5)).ToolTipText(NSLOCTEXT("Hypermonitors", "UiPin", "Pin to the device")).OnClicked_Lambda([this, Id] {
                 Toggle(Id);
                 return FReply::Handled();
             })[WindowPlace([this, Id] { return Pinned.Contains(Id); }, [this, Id] { return Pinned.Find(Id); })]] +
             SHorizontalBox::Slot().FillWidth(1).Padding(2, 0, 0, 0)
                 [SNew(SHypermonitorsButton).ButtonStyle(&ButtonStyle()).ButtonColorAndOpacity_Lambda([this, Item] { return FSlateColor(Selected == Item ? ButtonOrange : ButtonGrey); }).ContentPadding(FMargin(10, 2)).VAlign(VAlign_Center).OnClicked_Lambda([this, Item] {
                     Select(Item);
                     return FReply::Handled();
                 })[WindowRow(Item, [this, Item] { return bPinnedOnly || bAllNetworks ? HypermonitorsText::NetworkName(Item->Network) : FText::GetEmpty(); }, [this, Item] { return Selected == Item; })]]];
}

void UHypermonitorsHandheldWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    Graph.Reset();
}
