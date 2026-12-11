/*******************************************************************************
 * Copyright (c) 2024 AIT, HR Agrartechnik GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Michael Gafert - abstracted functions for better reusability
 *   Franz Höpfinger - map all channels of a module
 *******************************************************************************/

#include "PowerlinkFunctionBlockAI.h"

namespace forte::powerlink {

void PowerlinkFunctionBlockAI::cnSynchCallback() {
  CEplStackWrapper &eplStack = CEplStackWrapper::getInstance();
  sync.lock();

  const auto &procImageOut = eplStack.getProcImageOut();
  for (const auto &mappingValue : eplMapping.mCurrentValues) {
    short ioVal = 0x0000;
    char lowByte =
        (procImageOut[mappingValue->mPiOffset] & (0xFF << mappingValue->mBitOffset)) >> mappingValue->mBitOffset;
    char highByte =
        (procImageOut[mappingValue->mPiOffset + 1] & (0xFF << mappingValue->mBitOffset)) >> mappingValue->mBitOffset;
    ioVal = static_cast<short>((0xFF00 & (highByte << 8)) | (0xFF & lowByte));

    *reinterpret_cast<short *>(mappingValue->mCurrentValue) = ioVal;
  }

  sync.unlock();
}

void PowerlinkFunctionBlockAI::executePowerlinkEvent(const TEventID paEIID,
                                                     CEventChainExecutionThread *const paECET,
                                                     TEventID scmEventINITID,
                                                     TEventID scmEventREQID,
                                                     TEventID scmEventINITOID,
                                                     TEventID scmEventCNFID,
                                                     const CIEC_BOOL &var_QI,
                                                     CIEC_BOOL &var_QO,
                                                     const CIEC_USINT &var_CNID,
                                                     const CIEC_UINT &var_MODID) {
  if (paEIID == scmEventINITID) {
    if (var_QI == true) {
      initOk = false;

      CEplStackWrapper &eplStack = CEplStackWrapper::getInstance();

      CProcessImageMatrix *moduleIOs = eplStack.getProcessImageMatrixOut()->getModuleEntries(
          var_CNID.getUnsignedValue(), var_MODID.getUnsignedValue());

      if (moduleIOs) {
        // the stack callback iterates the mapping, a repeated INIT replaces it
        sync.lock();
        eplMapping.clear();
        // Inputs (process inputs) always start with i = 1; surplus channels, e.g., a
        // trailing BitUnused of older configurations, are ignored as there is no pin for them
        for (unsigned int i = 1; i < moduleIOs->getNrOfEntries(); i++) {
          eplMapping.mCurrentValues.push_back(new EplMapping::EplMappingValues(
              moduleIOs->getEntry(i)[0], moduleIOs->getEntry(i)[1], moduleIOs->getEntry(i)[2]));
        }
        sync.unlock();

        delete moduleIOs;
        eplStack.registerCallback(this);

        initOk = true;
      } else {
        DEVLOG_ERROR("[powerlink] No module IOs");
      }
    }

    sendOutputEvent(scmEventINITOID, paECET);
  } else if (paEIID == scmEventREQID) {
    if (var_QI == true && initOk) {
      sync.lock();
      EplMapping::TEplMappingList::iterator itEnd = eplMapping.mCurrentValues.end();
      EplMapping::TEplMappingList::iterator it = eplMapping.mCurrentValues.begin();
      for (TPortId i = 3; i < getFBInterfaceSpec().getNumDOs() && it != itEnd; i++, ++it) {
        short ioVal = 0x0000;
        ioVal = *reinterpret_cast<short *>((*it)->mCurrentValue);
        *static_cast<CIEC_INT *>(getDO(i)) = CIEC_INT(ioVal);
      }
      sync.unlock();
    }
    var_QO = var_QI;
    sendOutputEvent(scmEventCNFID, paECET);
  }
}

} // namespace forte::powerlink
