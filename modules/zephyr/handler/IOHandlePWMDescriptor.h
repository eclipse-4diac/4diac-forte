// Copyright (c) 2024, 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include <IOHandleDescriptor.h>
#include <cstdint>
#ifdef CONFIG_PINCTRL
#include <zephyr/drivers/pinctrl.h>
#else
struct pinctrl_dev_config;
#endif
#include <zephyr/drivers/pwm.h>
class IOHandlePWMDescriptor : public IOHandleDescriptor {
  public:
    IOHandlePWMDescriptor(std::string const &paId,
                          const pwm_dt_spec *paPwmSpec,
                          bool paHasSafeState = true,
                          uint32_t paSafePulseNs = 0,
                          const struct pinctrl_dev_config *paPinctrl = nullptr) :
        IOHandleDescriptor(paId, forte::io::IOMapper::In, Pwm),
        mPwmSpec(paPwmSpec),
        mHasSafeState(paHasSafeState),
        mSafePulseNs(paSafePulseNs),
        mPinctrl(paPinctrl) {
    }
    const pwm_dt_spec *getPwmSpec() const {
      return mPwmSpec;
    }
    bool hasSafeState() const {
      return mHasSafeState;
    }
    uint32_t getSafePulseNs() const {
      return mSafePulseNs;
    }
    const struct pinctrl_dev_config *getPinctrl() const {
      return mPinctrl;
    }

  protected:
    const pwm_dt_spec *mPwmSpec;
    const bool mHasSafeState;
    const uint32_t mSafePulseNs;
    const struct pinctrl_dev_config *mPinctrl;
};
