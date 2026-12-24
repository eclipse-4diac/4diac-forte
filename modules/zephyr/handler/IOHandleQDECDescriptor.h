// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include "IOHandleDescriptor.h"
#include <zephyr/device.h>
#ifdef CONFIG_PINCTRL
#include <zephyr/drivers/pinctrl.h>
#else
struct pinctrl_dev_config;
#endif
class IOHandleQDECDescriptor : public IOHandleDescriptor {
  public:
    IOHandleQDECDescriptor(std::string const &paId,
                           const struct device *paDev,
                           const struct pinctrl_dev_config *paPinctrl = nullptr) :
        IOHandleDescriptor(paId, forte::io::IOMapper::In, Qdec),
        mDev(paDev),
        mPinctrl(paPinctrl) {
    }
    const struct device *getQdecDev() const {
      return mDev;
    }
    const struct pinctrl_dev_config *getPinctrl() const {
      return mPinctrl;
    }

  private:
    const struct device *const mDev;
    const struct pinctrl_dev_config *const mPinctrl;
};
