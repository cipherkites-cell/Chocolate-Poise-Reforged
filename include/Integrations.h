#pragma once

namespace Integrations {
    inline bool bladeAndBluntInstalled = false;

    using GetStaminaMultiplierFn = float (*)(RE::Actor*);

    inline bool forHonorStaminaInstalled = false;
    inline GetStaminaMultiplierFn getStaminaMultiplier = nullptr;

    void Initialize();
}