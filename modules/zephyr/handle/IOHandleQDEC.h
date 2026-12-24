// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include "forte/io/mapper/io_handle.h"
#include <cstdint>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
class IODeviceController;
class IOHandleQDEC : public forte::io::IOHandle {
  public:
    IOHandleQDEC(IODeviceController &paDeviceCtrl, const struct device *paDev);
    ~IOHandleQDEC() override;
    void get(forte::CIEC_ANY &paState) override;
    void set(const forte::CIEC_ANY &paState) override;
    bool equal();
    bool isIrqDriven() const {
      return mIrqDriven;
    }

  private:
    const struct device *const mDev;
    int32_t mValue{0};
    bool mIrqDriven{false};
#ifdef CONFIG_SENSOR_TRIGGER
    struct qdec_work_ctx_t {
        struct k_work work;
        IOHandleQDEC *self;
    };
    qdec_work_ctx_t mWorkCtx{};
    struct sensor_trigger mTrigger {
        SENSOR_TRIG_DELTA, SENSOR_CHAN_ROTATION
    };
    static void triggerHandler(const struct device *paDev, const struct sensor_trigger *paTrig);
    static void workCallback(struct k_work *paItem);
#endif
};
