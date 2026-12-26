#pragma once
#include "CoreMinimal.h"
#include "HypermonitorsTypes.h"
#include "UI/FGInteractWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Views/SListView.h"
#include "HypermonitorsWidget.generated.h"

class AHypermonitorsSensor;
class SEditableTextBox;

/** What both windows share: how they open, take keys and close, and their frame with Save and Cancel. */
UCLASS(Abstract)
class HYPERMONITORS_API UHypermonitorsWindow : public UFGInteractWidget
{
    GENERATED_BODY()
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
    /** Between the title bar and the footer. */
    virtual TSharedRef<SWidget> Body() PURE_VIRTUAL(UHypermonitorsWindow::Body, return SNullWidget::NullWidget;);
    virtual float Width() const { return 780.f; }
    /** On opening and every 2 seconds: ask the server for what the window shows. */
    virtual void Poll() {}
    /** The answers. */
    virtual void OnDirectory() {}
    virtual void OnHistory(AHypermonitorsSensor *Sensor, const TArray<float> &History) {}
    /** Sends what was typed. False keeps the window open (a field shows why). */
    virtual bool Apply() { return true; }
    FReply Save();
    FReply Close();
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

/** A screen's: title, network, options, and which sensors in which order. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsScreenWindow : public UHypermonitorsWindow
{
    GENERATED_BODY()
  public:
    virtual void ReleaseSlateResources(bool ReleaseChildren) override;

  protected:
    virtual TSharedRef<SWidget> Body() override;
    virtual void Poll() override;
    virtual void OnDirectory() override;
    virtual bool Apply() override;

  private:
    using FItem = TSharedPtr<FHypermonitorsRow>;
    /** The list anew: picked sensors in their order, then the network's others by name, all narrowed by the search. */
    void Fill();
    TSharedRef<class ITableRow> MakeRow(FItem Item, const TSharedRef<class STableViewBase> &Owner);
    void Toggle(int32 Id);
    /** Picked sensors only: a place up (-1) or down (1). */
    void Move(FItem Item, int32 By);
    virtual float Width() const override { return IsBoard() ? 1340.f : 780.f; }
    bool IsBoard() const { return Edited.Layout == EHypermonitorsLayout::Board; }
    /** Under the settings: the picker, or the Board's editor. */
    void ShowLower();
    TSharedRef<SWidget> Picker();
    TSharedRef<SWidget> BoardEditor();
    TSharedRef<SWidget> SensorList(float Height);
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
    TSharedPtr<SEditableTextBox> TitleField, SearchField;
    TSharedPtr<SListView<FItem>> List;
    /** Every sensor, updated in place so the list's rows show new values without being remade; and those the list shows. */
    TArray<FItem> All, Shown;
    bool bListed = false, bAsked = false;
};
