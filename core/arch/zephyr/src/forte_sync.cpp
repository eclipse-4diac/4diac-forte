/************************************************************************************
 Copyright (c) 2023 KT Elektronik GmbH
 This program and the accompanying materials are made available under the
 terms of the Eclipse Public License 2.0 which is available at
 http://www.eclipse.org/legal/epl-2.0.

 SPDX-License-Identifier: EPL-2.0

 Contributors:
  Dirk Kaar - initial API and implementation and/or initial documentation
 ************************************************************************************/

#include "forte/arch/forte_sync.h"

namespace forte::arch {

  CZephyrSyncObject::CZephyrSyncObject() {
    mutex = static_cast<struct k_mutex *>(k_malloc(sizeof(struct k_mutex)));
    k_mutex_init(mutex);
  }

  CZephyrSyncObject::~CZephyrSyncObject() {
    k_free(mutex);
  }

} // namespace forte::arch

extern "C" {
__attribute__((weak)) unsigned char __atomic_load_1(const volatile void *ptr, int memorder) {
  ARG_UNUSED(memorder);
  const unsigned int key = irq_lock();
  const unsigned char val = *static_cast<const volatile unsigned char *>(ptr);
  irq_unlock(key);
  return val;
}
__attribute__((weak)) void __atomic_store_1(volatile void *ptr, unsigned char val, int memorder) {
  ARG_UNUSED(memorder);
  const unsigned int key = irq_lock();
  *static_cast<volatile unsigned char *>(ptr) = val;
  irq_unlock(key);
}
__attribute__((weak)) unsigned char __atomic_exchange_1(volatile void *ptr, unsigned char val, int memorder) {
  ARG_UNUSED(memorder);
  const unsigned int key = irq_lock();
  auto *const p = static_cast<volatile unsigned char *>(ptr);
  const unsigned char prev = *p;
  *p = val;
  irq_unlock(key);
  return prev;
}
__attribute__((weak)) bool __atomic_compare_exchange_1(
    volatile void *ptr, void *expected, unsigned char desired, bool weak, int success_memorder, int failure_memorder) {
  ARG_UNUSED(weak);
  ARG_UNUSED(success_memorder);
  ARG_UNUSED(failure_memorder);
  const unsigned int key = irq_lock();
  auto *const p = static_cast<volatile unsigned char *>(ptr);
  auto *const exp = static_cast<unsigned char *>(expected);
  const unsigned char cur = *p;
  bool ok = false;
  if (cur == *exp) {
    *p = desired;
    ok = true;
  } else {
    *exp = cur;
  }
  irq_unlock(key);
  return ok;
}
}
