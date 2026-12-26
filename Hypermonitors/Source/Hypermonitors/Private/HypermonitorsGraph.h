#pragma once
#include "HypermonitorsStyle.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

/** The last 10 minutes as a line, newest at the right, with the alarms as red lines across. */
class SHypermonitorsGraph : public SLeafWidget
{
  public:
    SLATE_BEGIN_ARGS(SHypermonitorsGraph) : _Thick(2.5f) {}
        SLATE_ARGUMENT(float, Thick)
    SLATE_END_ARGS()

    void Construct(const FArguments &Args) { Thick = Args._Thick; }
    void Show(const TArray<float> &InValues, float InBelow, float InAbove)
    {
        Values = InValues;
        Below = InBelow;
        Above = InAbove;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    const TArray<float> &GetValues() const { return Values; }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(200., 120.); }
    virtual int32 OnPaint(const FPaintArgs &, const FGeometry &Geometry, const FSlateRect &, FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &, bool) const override
    {
        if (Values.Num() < 2)
            return Layer;
        // From the lowest to the highest value or alarm, so both always show; a flat line runs through the middle.
        float Low = FMath::Min(Values), High = FMath::Max(Values);
        for (const float Alarm : {Below, Above})
            if (Alarm >= 0.f)
                Low = FMath::Min(Low, Alarm), High = FMath::Max(High, Alarm);
        if (High - Low < FMath::Max(.01f, FMath::Abs(High) * .001f))
            Low -= 1.f, High += 1.f;
        const FVector2f Size = Geometry.GetLocalSize();
        const auto Y = [&](float Value) { return 3.f + (1.f - (Value - Low) / (High - Low)) * (Size.Y - 6.f); };
        for (const float Alarm : {Below, Above})
            if (Alarm >= 0.f)
                FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>{FVector2f(0.f, Y(Alarm)), FVector2f(Size.X, Y(Alarm))}, ESlateDrawEffect::None,
                                             HypermonitorsUi::Red, true, Thick * .6f);
        const int32 Points = FMath::Max(GraphPoints, Values.Num());
        TArray<FVector2f> Path;
        Path.Reserve(Values.Num());
        for (int32 At = 0; At < Values.Num(); ++At)
            Path.Emplace(Size.X * float(Points - Values.Num() + At) / float(Points - 1), Y(Values[At]));
        FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Path), ESlateDrawEffect::None, HypermonitorsUi::Orange, true, Thick);
        return Layer + 1;
    }

  private:
    TArray<float> Values;
    float Below = -1.f, Above = -1.f, Thick = 2.5f;
    static constexpr int32 GraphPoints = 60; // 10 minutes, one every 10 s
};
