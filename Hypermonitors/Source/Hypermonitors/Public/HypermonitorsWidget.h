#pragma once
#include "CoreMinimal.h"
#include "HypermonitorsTypes.h"
#include "UI/FGInteractWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"
#include "HypermonitorsWidget.generated.h"

class AHypermonitorsSensor;
class SEditableTextBox;

/** What both windows share: how they open, take keys and close, and their frame with Save and Cancel. */
UCLASS(Abstract)
class HYPERMONITORS_API UHypermonitorsWindow : public UFGInteractWidget
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    UHypermonitorsWindow(const FObjectInitializer &ObjectInitializer);
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Key) override;
    virtual FReply NativeOnKeyDown(const FGeometry &Geometry, const FKeyEvent &Key) override;
    virtual void OnEscapePressed_Implementation() override;
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    /** The building's name. */
    virtual FText Title() const;
    /** Save and Cancel. */
    virtual TSharedRef<SWidget> Footer();
    /** Between the title bar and the footer. */
    virtual TSharedRef<SWidget> Body() PURE_VIRTUAL(UHypermonitorsWindow::Body, return SNullWidget::NullWidget;);
    virtual float Width() const { return 780.f; }
    /** On opening and every 2 seconds: ask the server for what the window shows. */
    virtual void Poll() {}
    /** The answers. */
    virtual void OnDirectory() {}
    virtual void OnHistory(AHypermonitorsSensor *Sensor, const TArray<float> &History) {}
    virtual void OnHistoryOf(int32 Id, const TArray<float> &History, float Below, float Above) {}
    /** Sends what was typed. False keeps the window open (a field shows why). */
    virtual bool Apply() { return true; }
    FReply Save();
    FReply Close();
    /** Closes this one and opens another on the same thing. */
    FReply Swap(TSubclassOf<UHypermonitorsWindow> To);
    class UHypermonitorsRemoteCallObject *Remote() const;
    /** A labelled text field; Enter in it saves. */
    TSharedRef<SWidget> Field(const TAttribute<FText> &Caption, TSharedPtr<SEditableTextBox> &Box, const FString &Value, const TAttribute<FText> &Hint, int32 MaxLength);
    /** Buttons for the networks in use, the default one and Also. Pick is called with the one clicked, IsPicked lights it. */
    void FillNetworks(const FString &Also, TFunction<void(const FString &)> Pick, TFunction<bool(const FString &)> IsPicked);
    /** The networks' buttons, in a box that scrolls if there are many. */
    TSharedRef<SWidget> NetworkButtons();
    TSharedPtr<class SBox> ContentRoot;
    TSharedPtr<class SWrapBox> Networks;
    FTimerHandle Timer;
    bool bClosing = false;
};

/** A monitor's or sensor's: live reading, the last 10 minutes, name, network and alarms. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsSensorWindow : public UHypermonitorsWindow
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    virtual TSharedRef<SWidget> Body() override;
    virtual void Poll() override;
    virtual void OnDirectory() override;
    virtual void OnHistory(AHypermonitorsSensor *Sensor, const TArray<float> &History) override;
    virtual bool Apply() override;

  private:
    /** As typed; the default network's shown name is the default network. */
    FString TypedNetwork() const;
    TSharedPtr<SEditableTextBox> NameField, NetworkField, BelowField, AboveField;
    TSharedPtr<class SHypermonitorsGraph> Graph;
    /** As picked, until Save. */
    EHypermonitorsMetric Metric = EHypermonitorsMetric::Main;
    EHypermonitorsFace Face = EHypermonitorsFace::Reading;
    bool bListed = false;
};

/** One with a list of every sensor, kept up to date, to search in. */
UCLASS(Abstract)
class HYPERMONITORS_API UHypermonitorsListWindow : public UHypermonitorsWindow
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    using FItem = TSharedPtr<FHypermonitorsRow>;
    virtual void Poll() override;
    virtual void OnDirectory() override;
    /** After every answer. bChanged: sensors came, went or were renamed; otherwise only their values changed. */
    virtual void OnListed(bool bChanged) {}
    /** Shown anew, from All and the search. */
    virtual void Fill() {}
    virtual TSharedRef<class ITableRow> MakeRow(FItem Item, const TSharedRef<class STableViewBase> &Owner) PURE_VIRTUAL(UHypermonitorsListWindow::MakeRow, return SNew(STableRow<FItem>, Owner););
    /** The search field, and the list under it. */
    TSharedRef<SWidget> SensorList(float Height);
    /** Its name or its network's has what is typed in the search field. */
    bool IsFound(const FHypermonitorsRow &Row) const;
    TSharedPtr<SEditableTextBox> SearchField;
    TSharedPtr<SListView<FItem>> List;
    /** Every sensor, updated in place so the list's rows show new values without being remade; and those the list shows. */
    TArray<FItem> All, Shown;
    bool bListed = false, bAsked = false;
};

/** What a screen's window sets up. */
struct FHypermonitorsShown
{
    FHypermonitorsScreenSettings Settings;
    TArray<int32> Picked;
    TArray<FHypermonitorsTile> Tiles;
    TArray<FHypermonitorsRow> Rows; // shown now
    FIntPoint Grid = FIntPoint(4, 3);
    FVector2D Area = FVector2D(950., 631.); // a Board's, in pixels
    int32 Most = 0; // sensors
};

/** A screen's: title, network, options, and which sensors in which order. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsScreenWindow : public UHypermonitorsListWindow
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    virtual TSharedRef<SWidget> Body() override;
    virtual void OnListed(bool bChanged) override;
    virtual bool Apply() override;
    /** Picked sensors in their order, then the network's others by name. */
    virtual void Fill() override;
    virtual TSharedRef<class ITableRow> MakeRow(FItem Item, const TSharedRef<class STableViewBase> &Owner) override;
    /** False when it is gone. */
    virtual bool Get(FHypermonitorsShown &Out) const;
    virtual void Send(const FHypermonitorsScreenSettings &Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles);
    virtual bool HasTotals() const { return true; }

  private:
    void Toggle(int32 Id);
    int32 Most = 0;
    /** Picked sensors only: a place up (-1) or down (1). */
    void Move(FItem Item, int32 By);
    virtual float Width() const override { return IsBoard() ? 1340.f : 780.f; }
    bool IsBoard() const { return Edited.Layout == EHypermonitorsLayout::Board; }
    /** Under the settings: the picker, or the Board's editor. */
    void ShowLower();
    TSharedRef<SWidget> Picker();
    TSharedRef<SWidget> BoardEditor();
    /** What can be done to the selected tile. */
    void ShowSelected();
    void ShowBoardRows();
    /** The board's sensors anew, as big as fit; on an empty one the sensors the screen showed. */
    void Arrange();
    FHypermonitorsScreenSettings Edited;
    TArray<int32> Picked;
    TSharedPtr<class SHypermonitorsBoard> Board;
    TSharedPtr<class SBox> Lower, Inspector;
    TSharedPtr<SEditableTextBox> HeadingField;
    TSharedPtr<SEditableTextBox> TitleField, PerPageField, SecondsField;
};

/** The Handheld Monitor's dashboard, set up as a screen is. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsDashboardWindow : public UHypermonitorsScreenWindow
{
    GENERATED_BODY()
  protected:
    virtual FText Title() const override;
    virtual TSharedRef<SWidget> Footer() override;
    virtual bool Get(FHypermonitorsShown &Out) const override;
    virtual void Send(const FHypermonitorsScreenSettings &Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles) override;
    virtual bool HasTotals() const override { return false; }
};

/** The Handheld Monitor's: every sensor, near or far, the last 10 minutes of the one clicked, and which are pinned. Nothing to save:
 *  a pin counts at once. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsHandheldWindow : public UHypermonitorsListWindow
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    virtual FText Title() const override;
    virtual TSharedRef<SWidget> Footer() override;
    virtual TSharedRef<SWidget> Body() override;
    virtual float Width() const override { return 1240.f; }
    virtual void Poll() override;
    virtual void OnListed(bool bChanged) override;
    virtual void OnHistoryOf(int32 Id, const TArray<float> &History, float Below, float Above) override;
    /** Pinned ones in their order; or all by name, those in alarm first. */
    virtual void Fill() override;
    virtual TSharedRef<class ITableRow> MakeRow(FItem Item, const TSharedRef<class STableViewBase> &Owner) override;

  private:
    void Select(FItem Item);
    void Toggle(int32 Id);
    FItem Selected;
    TArray<int32> Pinned;
    TSharedPtr<class SHypermonitorsGraph> Graph;
    float Below = -1.f, Above = -1.f; // the selected one's alarms
    bool bPinnedOnly = false, bAllNetworks = true;
    FString Network;
};
