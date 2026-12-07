#include "TEImpactConfigDataAsset.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

const FTEImpactSurfaceRule& UTEImpactConfigDataAsset::ResolveSurface(UPhysicalMaterial* Material) const
{
    if (Material)
    {
        if (const FTEImpactSurfaceRule* Exact = SurfaceRules.Find(Material))
        {
            return *Exact;
        }
        const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Material);
        if (Surface != SurfaceType_Default)
        {
            const FTEImpactSurfaceRule* Match = nullptr;
            for (const auto& Pair : SurfaceRules)
            {
                if (Pair.Key && Pair.Key->SurfaceType == Surface)
                {
                    // A malformed duplicate must not select a rule based on TMap iteration order.
                    if (Match) return DefaultRule;
                    Match = &Pair.Value;
                }
            }
            if (Match) return *Match;
        }
    }
    return DefaultRule;
}

