/************************************************************************************
 Copyright (c) 2026 KT Elektronik GmbH
 This program and the accompanying materials are made available under the
 terms of the Eclipse Public License 2.0 which is available at
 http://www.eclipse.org/legal/epl-2.0.

 SPDX-License-Identifier: EPL-2.0

 Contributors:
  Dirk Kaar - initial API and implementation and/or initial documentation
 ************************************************************************************/

#ifndef IOHANDLELEDSTRIPDESCRIPTOR_H
#define IOHANDLELEDSTRIPDESCRIPTOR_H

#include <IOHandleDescriptor.h>
#include <zephyr/device.h>
#ifdef CONFIG_PINCTRL
#include <zephyr/drivers/pinctrl.h>
#else
struct pinctrl_dev_config;
#endif

class IOHandleLEDStripDescriptor : public IOHandleDescriptor {
  public:
    IOHandleLEDStripDescriptor(std::string const &paId,
                               const struct device *paStripDev,
                               const size_t paChainLength,
                               const struct pinctrl_dev_config *paPinctrl = nullptr) :
        IOHandleDescriptor(paId, forte::io::IOMapper::Out, LedStrip),
        mStripDev(paStripDev),
        mChainLength(paChainLength) {
    }

    const struct device *getStripDev() const {
      return mStripDev;
    }

    size_t getChainLength() const {
      return mChainLength;
    }

  protected:
    const struct device *mStripDev;
    size_t mChainLength;
    const struct pinctrl_dev_config *mPinctrl;
};

#endif // IOHANDLELEDSTRIPDESCRIPTOR_H
