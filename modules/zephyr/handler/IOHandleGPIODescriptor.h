// Copyright (c) 2024, 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include "IOHandleDescriptor.h"
#include <zephyr/drivers/gpio.h>
class IOHandleGPIODescriptor : public IOHandleDescriptor {
  public:
    IOHandleGPIODescriptor(std::string const &paId,
                           forte::io::IOMapper::Direction paDirection,
                           const gpio_dt_spec *paGpioSpec,
                           gpio_flags_t paFlags,
                           bool paHasSafeState = true,
                           bool paSafeValue = false) :
        IOHandleDescriptor(paId, paDirection, IOHandleDescriptor::Gpio),
        mGpioSpec(paGpioSpec),
        mFlags(paFlags),
        mHasSafeState(paHasSafeState),
        mSafeValue(paSafeValue) {
    }
    const gpio_dt_spec *getGpioSpec() const {
      return mGpioSpec;
    }
    gpio_flags_t getFlags() const {
      return mFlags;
    }
    bool hasSafeState() const {
      return mHasSafeState;
    }
    bool getSafeValue() const {
      return mSafeValue;
    }

  private:
    const gpio_dt_spec *const mGpioSpec;
    const gpio_flags_t mFlags;
    const bool mHasSafeState;
    const bool mSafeValue;
};
