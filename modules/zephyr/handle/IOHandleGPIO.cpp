/************************************************************************************
 Copyright (c) 2024 KT Elektronik GmbH
 This program and the accompanying materials are made available under the
 terms of the Eclipse Public License 2.0 which is available at
 http://www.eclipse.org/legal/epl-2.0.

 SPDX-License-Identifier: EPL-2.0

 Contributors:
  Dirk Kaar - initial API and implementation and/or initial documentation
 ************************************************************************************/

#include "IOHandleGPIO.h"
#include "forte/datatypes/forte_bool.h"

using namespace forte;

IOHandleGPIO::IOHandleGPIO(IODeviceController &paDeviceCtrl,
                           IOMapper::Direction paDirection,
                           const gpio_dt_spec *paGPIOSpec,
                           gpio_flags_t paFlags) :
    IOHandle(paDeviceCtrl, paDirection, CIEC_ANY::e_BOOL),
    mGPIOSpec(paGPIOSpec) {
  if ((paFlags & GPIO_OUTPUT) != 0) {
    setHasSafeState(true);
    mSafeValue = false;
  }
  if (!gpio_is_ready_dt(getGPIOSpec())) {
    DEVLOG_ERROR("IOHandleGPIO::IOHandleGPIO: device %s is not ready\n", getGPIOSpec()->port->name);
    return;
  }
  const gpio_flags_t ioFlags = paFlags & ~GPIO_INT_MASK;
  int ret = gpio_pin_configure_dt(getGPIOSpec(), ioFlags);
  if (ret != 0) {
    DEVLOG_ERROR("IOHandleGPIO::IOHandleGPIO: error %d, failed to configure %s pin %d\n", ret,
                 getGPIOSpec()->port->name, getGPIOSpec()->pin);
    return;
  }
  k_work_init(&mGPIOWorkCtx.work, work_callback);
  mGPIOWorkCtx.self = this;
  const gpio_flags_t intFlags = paFlags & GPIO_INT_MASK;
  mUsingCallback = isInput() && 0 != intFlags;
  if (!mUsingCallback) {
    return;
  }
  ret = gpio_pin_interrupt_configure_dt(getGPIOSpec(), intFlags);
  if (ret != 0) {
    DEVLOG_ERROR("IOHandleGPIO::IOHandleGPIO: error %d, failed to configure interrupt on %s pin %d\n", ret,
                 getGPIOSpec()->port->name, getGPIOSpec()->pin);
    return;
  }
  gpio_init_callback(&mGPIOCallbackCtx.gpio_cb_data, irq_callback, BIT(getGPIOSpec()->pin));
  mGPIOCallbackCtx.self = this;
  ret = gpio_add_callback(getGPIOSpec()->port, &mGPIOCallbackCtx.gpio_cb_data);
  if (ret != 0) {
    DEVLOG_ERROR("IOHandleGPIO::IOHandleGPIO: error %d, failed to add callback on %s pin %d\n", ret,
                 getGPIOSpec()->port->name, getGPIOSpec()->pin);
    return;
  }
}

IOHandleGPIO::~IOHandleGPIO() {
  unregisterHandle();
  if (getGPIOSpec() != nullptr && device_is_ready(getGPIOSpec()->port)) {
    (void) gpio_pin_configure_dt(getGPIOSpec(), GPIO_DISCONNECTED);
  }
  DEVLOG_INFO("IOHandleGPIO dtor\n");
  if (!mUsingCallback) {
    return;
  }
  gpio_pin_interrupt_configure_dt(getGPIOSpec(), GPIO_INT_DISABLE);
  gpio_remove_callback(getGPIOSpec()->port, &mGPIOCallbackCtx.gpio_cb_data);
  k_work_sync sync;
  k_work_cancel_sync(&mGPIOWorkCtx.work, &sync);
  mState = DESTROY;
}

void IOHandleGPIO::get(CIEC_ANY &paState) {
  DEVLOG_DEBUG("IOHandleGPIO::get\n");
  const auto prevState = mState;
  const bool eq = equal();
  static_cast<CIEC_BOOL &>(paState) = CIEC_BOOL(mValue);
  if (prevState == IDLE && !eq && hasObserver()) {
    onChange();
  }
  mState = IDLE;
}

void IOHandleGPIO::forceSafe() {
  gpio_pin_set_dt(getGPIOSpec(), mSafeValue ? 1 : 0);
}

void IOHandleGPIO::set(const CIEC_ANY &paState) {
  DEVLOG_DEBUG("IOHandleGPIO::set\n");
  const CIEC_BOOL value = static_cast<const CIEC_BOOL &>(paState);
  mValue = value;
  gpio_pin_set_dt(getGPIOSpec(), value);
  mController.handleChangeEvent(this);
}

bool IOHandleGPIO::equal() {
  DEVLOG_DEBUG("IOHandleGPIO::equal\n");
  bool value = gpio_pin_get_dt(getGPIOSpec());
  bool eq = (value == mValue);
  if (!eq) {
    mState = NEWDATA;
    mValue = value;
  }
  return eq;
}

void IOHandleGPIO::irq_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
  DEVLOG_DEBUG("IOHandleGPIO::irq_callback\n");
  gpio_callback_context_t *ctx = CONTAINER_OF(cb, gpio_callback_context_t, gpio_cb_data);
  k_work_submit(&ctx->self->mGPIOWorkCtx.work);
}

void IOHandleGPIO::work_callback(struct k_work *item) {
  DEVLOG_DEBUG("IOHandleGPIO::work_callback\n");
  gpio_work_context_t *ctx = CONTAINER_OF(item, gpio_work_context_t, work);
  // Use this to notify IOHandle of asynchronous value changes, i.e. IRQs
  ctx->self->mState = NEWDATA;
  if (ctx->self->hasObserver()) {
    ctx->self->onChange();
  }
}
