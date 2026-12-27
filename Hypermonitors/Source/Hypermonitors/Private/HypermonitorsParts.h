#pragma once
// Our own models and materials, by name. Inline and in a namespace, so unity builds don't clash.
#include "Engine/StaticMesh.h"
#include "HypermonitorsTypes.h"
#include "UObject/StrongObjectPtr.h"

namespace HypermonitorsParts
{
/** Loaded once, by the class default objects, and kept: a load while a world streams in would stall the game. */
template <typename T> T *Asset(const FString &Name)
{
    static TMap<FString, TStrongObjectPtr<UObject>> Loaded;
    if (const TStrongObjectPtr<UObject> *Known = Loaded.Find(Name))
        return Cast<T>(Known->Get());
    T *Found = LoadObject<T>(nullptr, *FString::Printf(TEXT("/Hypermonitors/Models/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn);
    if (!Found)
    {
#if WITH_EDITOR
        // A build's first editor run is the one that imports them, and an error would fail it.
        UE_LOG(LogHypermonitors, Warning, TEXT("No %s yet"), *Name);
#else
        UE_LOG(LogHypermonitors, Error, TEXT("Could not load %s; what needs it shows without it"), *Name);
#endif
    }
    Loaded.Add(Name, TStrongObjectPtr<UObject>(Found));
    return Found;
}

inline UStaticMesh *Mesh(const TCHAR *Name) { return Asset<UStaticMesh>(FString(TEXT("SM_Hypermonitors")) + Name); }
} // namespace HypermonitorsParts
