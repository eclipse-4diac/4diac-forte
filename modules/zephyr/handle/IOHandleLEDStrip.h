/************************************************************************************
 Copyright (c) 2026 KT Elektronik GmbH
 This program and the accompanying materials are made available under the
 terms of the Eclipse Public License 2.0 which is available at
 http://www.eclipse.org/legal/epl-2.0.

 SPDX-License-Identifier: EPL-2.0

 Contributors:
  Dirk Kaar - initial API and implementation and/or initial documentation
 ************************************************************************************/

#ifndef ZEPHYR_IO_HANDLE_LED_STRIP_H
#define ZEPHYR_IO_HANDLE_LED_STRIP_H

#include "forte/datatypes/forte_dword.h"

#include <IODeviceController.h>

#include <zephyr/device.h>
#ifdef CONFIG_LED_STRIP
#include <zephyr/drivers/led_strip.h>
#include <vector>
#endif

class IOHandleLEDStrip : public forte::io::IOHandle {
    using IOHandle = forte::io::IOHandle;
    using IOMapper = forte::io::IOMapper;
    using CIEC_ANY = forte::CIEC_ANY;
    using CIEC_DWORD = forte::CIEC_DWORD;

  public:
    IOHandleLEDStrip(IODeviceController &paDeviceCtrl, const struct device *paStripDev, size_t paChainLength);
    ~IOHandleLEDStrip() override;

    void get(CIEC_ANY &paState) override;
    void set(const CIEC_ANY &paState) override;

  private:
    void writeRgb(uint32_t paRgb);

    const struct device *const mStripDev;
    const size_t mChainLength;
#ifdef CONFIG_LED_STRIP
    std::vector<struct led_rgb> mPixels;
#endif
    CIEC_DWORD mValue{0};
};

#endif /* ifndef ZEPHYR_IO_HANDLE_LED_STRIP_H */
