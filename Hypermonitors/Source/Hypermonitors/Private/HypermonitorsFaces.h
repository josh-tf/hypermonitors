#pragma once
#include "HypermonitorsStyle.h"
#include "UObject/StrongObjectPtr.h"

/** Draws one face, and keeps its icons loaded and their brushes alive: it has to outlive the widgets it made. */
struct FHypermonitorsFaces
{
    /** An Inline Monitor's, 560 x 280 at a scale of 1. Below and Above are the alarms, for a graph. */
    TSharedRef<SWidget> Sensor(const FHypermonitorsRow &Row, double Scale = 1., float Below = -1.f, float Above = -1.f);
    TSharedRef<SWidget> RowLine(const FHypermonitorsRow &Row, bool bShaded, double Scale, bool bNetwork = false);
    /** The Handheld Monitor's, 90 high: name and number over the bar. */
    TSharedRef<SWidget> HandheldRow(const FHypermonitorsRow &Row, bool bShaded);
    TSharedRef<SWidget> Total(const FHypermonitorsRow &Row, double Scale = 1.);
    /** Make gets the number of what goes there, and its place in the column. */
    static TSharedRef<SWidget> Table(const HypermonitorsUi::FPage &Fit, int32 Page, TFunctionRef<TSharedRef<SWidget>(int32, int32)> Make);
    /** The Board layout. Pages: raised to what its longest list needs. */
    TSharedRef<SWidget> Board(const TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsRow> &Rows, const FIntPoint &Grid, const FVector2D &Area, bool bAlarmsFirst, int32 Page, int32 &Pages);

    static double PixelsPerCm(const FVector2D &SizeCm);
    /** A strip has no room for one. */
    static bool HasTitle(const FVector2D &Face) { return Face.Y > 250.; }
    static constexpr float TitleHeight = 64.f;
    /** What the title and keys leave of the Handheld Monitor's, 900 x 600. */
    static inline const FVector2D HandheldArea = FVector2D(900., 496.);
    /** What the title leaves of a face, in pixels. */
    static FVector2D BoardArea(const FVector2D &Face);

    bool bIconsLoading = false; // an icon was drawn before its sharp version was in memory

  private:
    TSharedRef<SWidget> Picture(UTexture2D *Texture, float Size);
    /** Null without one, or while the game still loads its list. */
    UTexture2D *NetworkIcon(const FHypermonitorsReading &Of);
    /** Its name, behind the icon of the network it is on, if that has one. */
    TSharedRef<SWidget> Named(const FHypermonitorsRow &Row, int32 FontSize, bool bBold = false);
    TSharedRef<SWidget> Icon(const FHypermonitorsReading &Of, float Size, double Scale = 1.);
    TSharedRef<SWidget> Listed(const FHypermonitorsTile &Tile, const TArray<FHypermonitorsRow> &Rows, const FVector2D &Size, bool bAlarmsFirst, int32 Page, int32 &Pages);
    TArray<TStrongObjectPtr<UTexture2D>> Icons;
    TArray<TSharedPtr<FSlateBrush>> Brushes;
};
