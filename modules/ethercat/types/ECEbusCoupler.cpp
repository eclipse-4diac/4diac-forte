/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude and Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Moritz Pflaum - initial API and implementation
 *******************************************************************************/

#include "ECEbusCoupler.h"

#include "../handler/bus.h"
#include "forte/iec61131_functions/func_ADD.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {
  namespace {
    const auto cEbusCouplerSocketNames = std::array{"ECEthIn"_STRID};
    const auto cEbusCouplerPlugNames = std::array{"ECEbusOut"_STRID, "ECEthOut"_STRID};
  } // namespace

  DEFINE_GENERIC_FIRMWARE_FB(FORTE_ECEbusCoupler, "eclipse4diac::io::ethercat::GEN_ECEbusCoupler"_STRID)

  FORTE_ECEbusCoupler::FORTE_ECEbusCoupler(const forte::StringId paInstanceNameId, CFBContainer &paContainer) :
      FORTE_ECDeviceBase(paInstanceNameId, paContainer, ECBusDeviceHandler::DeviceType::ECDevice),
      var_ECEthIn("ECEthIn"_STRID, *this, 0),
      var_ECEbusOut("ECEbusOut"_STRID, *this, 1),
      var_ECEthOut("ECEthOut"_STRID, *this, 2) {
  }

  bool FORTE_ECEbusCoupler::createInterfaceSpec(const char *paConfigString, SFBInterfaceSpec &paInterfaceSpec) {
    if (!FORTE_ECDeviceBase::createInterfaceSpec(paConfigString, paInterfaceSpec)) {
      return false;
    }
    paInterfaceSpec.mSocketNames = cEbusCouplerSocketNames;
    paInterfaceSpec.mPlugNames = cEbusCouplerPlugNames;
    return true;
  }

  void FORTE_ECEbusCoupler::executeEvent(const TEventID paEIID, CEventChainExecutionThread *const paECET) {
    if (BusAdapterIn().INIT() == paEIID) {
      mEbusQO = true;
      mEthQO = true;
      if (BusAdapterIn().var_QI == true) {
        mEthStarted = false;
        initSlave();
        if (hasEbusBranch() || hasEthBranch()) {
          sendOutputEvent(scmEventINDID, paECET);
        }
        if (hasEbusBranch()) {
          initBranch(*var_ECEbusOut, func_ADD(BusAdapterIn().var_Index, CIEC_UINT(1)), paECET);
        } else if (hasEthBranch()) {
          initEthBranch(paECET);
        } else {
          confirmInit(paECET);
        }
      } else {
        deInitSlave();
        if (hasEbusBranch() || hasEthBranch()) {
          sendOutputEvent(scmEventINDID, paECET);
        }
        if (mEthStarted && hasEthBranch()) {
          deInitBranch(*var_ECEthOut, paECET);
        } else if (hasEbusBranch()) {
          deInitBranch(*var_ECEbusOut, paECET);
        } else {
          confirmInit(paECET);
        }
      }
    } else if (var_ECEbusOut->INITO() == paEIID) {
      mEbusQO = (var_ECEbusOut->var_QO == true);
      if (BusAdapterIn().var_QI == true && hasEthBranch()) {
        initEthBranch(paECET);
      } else {
        confirmInit(paECET);
      }
    } else if (var_ECEthOut->INITO() == paEIID) {
      mEthQO = (var_ECEthOut->var_QO == true);
      if (BusAdapterIn().var_QI == false) {
        mEthStarted = false;
        if (hasEbusBranch()) {
          deInitBranch(*var_ECEbusOut, paECET);
        } else {
          confirmInit(paECET);
        }
      } else {
        confirmInit(paECET);
      }
    } else {
      FORTE_ECDeviceBase::executeEvent(paEIID, paECET);
    }
  }

  bool FORTE_ECEbusCoupler::hasEbusBranch() {
    return var_ECEbusOut.getAdapterBlock()->getPeer() != nullptr;
  }

  bool FORTE_ECEbusCoupler::hasEthBranch() {
    return var_ECEthOut.getAdapterBlock()->getPeer() != nullptr;
  }

  void FORTE_ECEbusCoupler::initBranch(forte::io::IOConfigFBMultiAdapter &paBranch,
                                       const CIEC_UINT &paIndex,
                                       CEventChainExecutionThread *const paECET) {
    paBranch.var_QI = BusAdapterIn().var_QI;
    paBranch.var_Index = paIndex;
    paBranch.var_MasterId = BusAdapterIn().var_MasterId;
    sendAdapterEvent(paBranch, forte::io::IOConfigFBMultiAdapter::scmEventINITID, paECET);
  }

  void FORTE_ECEbusCoupler::initEthBranch(CEventChainExecutionThread *const paECET) {
    // the E-Bus branch has registered its devices by now; without a master the branch reports that error itself
    CIEC_UINT index = func_ADD(BusAdapterIn().var_Index, CIEC_UINT(1));
    auto *master = forte::io::IOConfigFBMultiMaster::getMasterById(
        static_cast<CIEC_UINT::TValueType>(BusAdapterIn().var_MasterId));
    if (master != nullptr && master->getDeviceController() != nullptr) {
      auto &bus = *static_cast<ECBusHandler *>(master->getDeviceController());
      index = CIEC_UINT(static_cast<CIEC_UINT::TValueType>(bus.nextFreeDeviceIndex()));
    }
    mEthStarted = true;
    initBranch(*var_ECEthOut, index, paECET);
  }

  void FORTE_ECEbusCoupler::deInitBranch(forte::io::IOConfigFBMultiAdapter &paBranch,
                                         CEventChainExecutionThread *const paECET) {
    paBranch.var_QI = BusAdapterIn().var_QI;
    sendAdapterEvent(paBranch, forte::io::IOConfigFBMultiAdapter::scmEventINITID, paECET);
  }

  void FORTE_ECEbusCoupler::confirmInit(CEventChainExecutionThread *const paECET) {
    BusAdapterIn().var_QO = CIEC_BOOL(QO() == true && mEbusQO && mEthQO);
    sendAdapterEvent(BusAdapterIn(), forte::io::IOConfigFBMultiAdapter::scmEventINITOID, paECET);
  }

  forte::IPlugPin *FORTE_ECEbusCoupler::getPlugPinUnchecked(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_ECEbusOut;
      case 1: return &var_ECEthOut;
      default: break;
    }
    return nullptr;
  }

  forte::ISocketPin *FORTE_ECEbusCoupler::getSocketPinUnchecked(const size_t paIndex) {
    return (paIndex == 0) ? &var_ECEthIn : nullptr;
  }

} // namespace forte::eclipse4diac::io::ethercat
