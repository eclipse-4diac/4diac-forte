// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#include "IOHandleQDEC.h"
#include "IODeviceController.h"
#include "forte/datatypes/forte_dint.h"
#include "forte/util/devlog.h"
using namespace forte;
using forte::io::IOMapper;
IOHandleQDEC::IOHandleQDEC(IODeviceController &paDeviceCtrl, const struct device *paDev) :
    IOHandle(paDeviceCtrl, IOMapper::In, CIEC_ANY::e_DINT),
    mDev(paDev) {
  if (mDev == nullptr || !device_is_ready(mDev)) {
    DEVLOG_ERROR("IOHandleQDEC: device not ready\n");
    return;
  }
#ifdef CONFIG_SENSOR_TRIGGER
  k_work_init(&mWorkCtx.work, workCallback);
  mWorkCtx.self = this;
  if (sensor_trigger_set(mDev, &mTrigger, triggerHandler) == 0) {
    mIrqDriven = true;
  }
#endif
}
IOHandleQDEC::~IOHandleQDEC() {
#ifdef CONFIG_SENSOR_TRIGGER
  if (mIrqDriven && mDev != nullptr) {
    (void) sensor_trigger_set(mDev, &mTrigger, nullptr);
  }
  struct k_work_sync sync;
  k_work_cancel_sync(&mWorkCtx.work, &sync);
#endif
}
void IOHandleQDEC::get(CIEC_ANY &paState) {
  (void) equal();
  static_cast<CIEC_DINT &>(paState) = CIEC_DINT(mValue);
}
void IOHandleQDEC::set(const CIEC_ANY &paState) {
  (void) paState;
  DEVLOG_ERROR("IOHandleQDEC::set unsupported\n");
}
bool IOHandleQDEC::equal() {
  if (mDev == nullptr || !device_is_ready(mDev)) {
    return true;
  }
  if (sensor_sample_fetch(mDev) != 0) {
    return true;
  }
  struct sensor_value val {};
  if (sensor_channel_get(mDev, SENSOR_CHAN_ROTATION, &val) != 0) {
    return true;
  }
  if (val.val1 != mValue) {
    mValue = val.val1;
    return false;
  }
  return true;
}
#ifdef CONFIG_SENSOR_TRIGGER
void IOHandleQDEC::triggerHandler(const struct device *paDev, const struct sensor_trigger *paTrig) {
  (void) paDev;
  auto *ctx = CONTAINER_OF(paTrig, qdec_work_ctx_t, mTrigger);
  k_work_submit(&ctx->work);
}
void IOHandleQDEC::workCallback(struct k_work *paItem) {
  auto *ctx = CONTAINER_OF(paItem, qdec_work_ctx_t, work);
  if (!ctx->self->equal() && ctx->self->hasObserver()) {
    ctx->self->onChange();
  }
}
#endif
