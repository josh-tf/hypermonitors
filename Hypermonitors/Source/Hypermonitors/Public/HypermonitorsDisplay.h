#pragma once
#include "Components/WidgetComponent.h"
#include "CoreMinimal.h"
#include "HypermonitorsTypes.h"
#include "HypermonitorsDisplay.generated.h"

/** The live face of a monitor or screen: Slate drawn to a texture, only on change and only while the local player is near and
 *  in front of it. Otherwise it isn't even registered: no texture, no tick, nothing in the scene.
 *  Made at runtime on clients (never in a constructor, or holograms would copy it). */
UCLASS()
class HYPERMONITORS_API UHypermonitorsDisplay : public UWidgetComponent
{
    GENERATED_BODY()
  public:
    UHypermonitorsDisplay(const FObjectInitializer &ObjectInitializer);
    /** Null on a dedicated server. At is relative to Owner's root, the middle of the face; the face looks along +Y turned by Yaw. */
    static UHypermonitorsDisplay *Make(AActor *Owner, const FVector &At, float Yaw, const FVector2D &SizeCm, float Range);
    /** History and the alarms are for a graph. */
    void ShowSensor(const FString &Name, const FHypermonitorsReading &Reading, EHypermonitorsFace Style, const TArray<float> &History, const FHypermonitorsSensorSettings &Alarms);
    void ShowScreen(const FHypermonitorsScreenSettings &Settings, const TArray<FHypermonitorsRow> &Rows, int32 RowsPerColumn, int32 Columns);

  protected:
    virtual void DrawWidgetToRenderTarget(float DeltaTime) override;
    virtual void UpdateRenderTarget(FIntPoint DesiredRenderTargetSize) override;

  private:
    /** Each 0.5 s: near or far, and the next page. */
    void Check();
    void SetNear(bool bNow);
    /** The face is made anew when it is next drawn. */
    void Redraw();
    int32 PageCount() const { return FMath::Max(1, FMath::DivideAndRoundUp(Rows.Num(), FMath::Max(1, PerPage))); }
    TSharedRef<SWidget> SensorFace(const FHypermonitorsRow &Row, double Scale = 1.);
    TSharedRef<SWidget> ScreenFace();
    TSharedRef<SWidget> RowFace(const FHypermonitorsRow &Row, bool bShaded, double Scale);
    /** The item's picture, or an empty space of the same size. Scale is how much bigger it is drawn. */
    TSharedRef<SWidget> Icon(const FHypermonitorsReading &Of, float Size, double Scale = 1.);
    float Range = 4000.f;
    bool bIconsLoading = false; // an icon was drawn before its sharp version was in memory
    int32 IconRedraws = 0;
    bool bNear = false, bDirty = false, bScreen = false;
    int32 Page = 0, PerPage = 96; // worked out when it is drawn
    double PageAt = 0.;
    /** A sensor's own, and its alarms. */
    FHypermonitorsRow Sensor;
    float Below = -1.f, Above = -1.f;
    FHypermonitorsScreenSettings Settings;
    TArray<FHypermonitorsRow> Rows;
    /** How many fit at the normal size. */
    int32 RowsPerColumn = 9, Columns = 1;
    FTimerHandle Timer;
    /** Stays the same widget while its content changes, or the engine would draw it off screen too. */
    TSharedPtr<class SBox> Content;
    /** The item icons on it, kept loaded and their brushes alive while it shows. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> Icons;
    TArray<TSharedPtr<FSlateBrush>> Brushes;
};
