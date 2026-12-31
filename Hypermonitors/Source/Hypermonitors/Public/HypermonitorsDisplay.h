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
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    UHypermonitorsDisplay(const FObjectInitializer &ObjectInitializer);
    /** Null on a dedicated server. At is relative to Owner's root, the middle of the face; the face looks along +Y turned by Yaw. */
    static UHypermonitorsDisplay *Make(AActor *Owner, const FVector &At, float Yaw, const FVector2D &SizeCm, float Range);
    /** History and the alarms are for a graph. */
    void ShowSensor(const FString &Name, const FHypermonitorsReading &Reading, EHypermonitorsFace Style, const TArray<float> &History, const FHypermonitorsSensorSettings &Alarms);
    void ShowScreen(const FHypermonitorsScreenSettings &Settings, const TArray<FHypermonitorsRow> &Rows, int32 RowsPerColumn, int32 Columns,
                    const TArray<FHypermonitorsTile> &Tiles, const FIntPoint &Grid);
    /** The Handheld Monitor's: few and big, as it is small. Pinned: how many of the player's own. Scan goes before the rest. */
    void ShowHandheld(const FHypermonitorsScreenSettings &Settings, const TArray<FHypermonitorsRow> &Rows, const TArray<FHypermonitorsTile> &Tiles, const FIntPoint &Grid, int32 Pinned, int32 LeftOut,
                      const FHypermonitorsScan &Scan);

  protected:
    virtual void DrawWidgetToRenderTarget(float DeltaTime) override;
    virtual void UpdateRenderTarget(FIntPoint DesiredRenderTargetSize) override;

  private:
    /** Each 0.5 s: near or far, and the next page. */
    void Check();
    void SetNear(bool bNow);
    /** The face is made anew when it is next drawn. */
    void Redraw();
    TSharedRef<SWidget> ScreenFace();
    TSharedRef<SWidget> HandheldFace();
    /** One building's reading, as big as it goes, and its other numbers. */
    TSharedRef<SWidget> ScanFace();

    float Range = 4000.f;
    int32 IconRedraws = 0;
    bool bNear = false, bDirty = false, bScreen = false, bHandheld = false;
    int32 Page = 0, Pages = 1; // worked out when it is drawn
    double PageAt = 0.;
    /** A sensor's own, and its alarms. */
    FHypermonitorsRow Sensor;
    float Below = -1.f, Above = -1.f;
    FHypermonitorsScreenSettings Settings;
    TArray<FHypermonitorsRow> Rows;
    /** How many fit at the normal size. */
    int32 RowsPerColumn = 9, Columns = 1, LeftOut = 0, Pinned = 0;
    TArray<FHypermonitorsTile> Tiles;
    FHypermonitorsScan Scan;
    FIntPoint Grid = FIntPoint(1, 1);
    FTimerHandle Timer;
    /** Stays the same widget while its content changes, or the engine would draw it off screen too. */
    TSharedPtr<class SBox> Content;
    TSharedPtr<struct FHypermonitorsFaces> Faces;
};
