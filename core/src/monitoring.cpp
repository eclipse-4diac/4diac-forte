
/*******************************************************************************
 * Copyright (c) 2015, 2026 fortiss GmbH, Johannes Kepler University,
 *                          Primetals Technologies Austria GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Alois Zoitl - initial implementation and rework communication infrastructure
 *   Martin Melik Merkumians - adds functionality for W/CHAR
 *   Markus Meingast - Change type of CWatchEntry::mPortId to TNameIdentifier
 *******************************************************************************/

#include "monitoring.h"

#include <algorithm>
#include "forte/config/forte_config.h"
#include "forte/funcbloc.h"
#include "forte/resource.h"
#include "resource_internal.h"
#include "forte/ecet.h"
#include "forte/util/string_utils.h"
#include "forte/datatypes/forte_udint.h"
#include "forte/datatypes/forte_bool.h"
#include <string>
#include <string_view>

using namespace std::string_view_literals;

namespace forte {
  namespace internal {
    constexpr std::string_view cgClosingXMLTag = "\">"sv;
    constexpr char cgNameDelimiter = '.';

    namespace {
      constexpr auto watchEntryComparator = [](const CWatchEntry &paItem, std::span<const StringId> paPortId) {
        return paItem.getPortId() < paPortId;
      };

      constexpr auto monitoringEntryComparator =
          [](const SFBMonitoringEntry &paItem, const CFunctionBlock *const paFB) { return &paItem.getFB() < paFB; };

      void createFullFBName(std::string &paFullName, std::span<const StringId> paNameList) {
        util::join(paNameList.begin(), paNameList.end(), {}, cgNameDelimiter, paFullName);
      }

      void
      addDataWatch(SFBMonitoringEntry &paFBMonitoringEntry, std::span<const StringId> paPortId, CIEC_ANY &paDataVal) {
        auto &dataWatches = paFBMonitoringEntry.mWatchedDataPoints;
        auto it = std::lower_bound(dataWatches.begin(), dataWatches.end(), paPortId, watchEntryComparator);

        if (it != dataWatches.end() && it->getPortId() == paPortId) {
          // the data point is already in the watch list
          return;
        }

        dataWatches.emplace(it, paPortId, paDataVal, paFBMonitoringEntry.getFB().getAbsDataPortNum(paPortId.front()));
      }

      bool removeDataWatch(SFBMonitoringEntry &paFBMonitoringEntry, std::span<const StringId> paPortId) {
        auto &dataWatches = paFBMonitoringEntry.mWatchedDataPoints;
        auto it = std::lower_bound(dataWatches.begin(), dataWatches.end(), paPortId, watchEntryComparator);

        if (it != dataWatches.end() && it->getPortId() == paPortId) {
          dataWatches.erase(it);
          return true;
        }
        return false;
      }

      void addEventWatch(SFBMonitoringEntry &paFBMonitoringEntry,
                         std::span<const StringId> paPortId,
                         TForteUInt32 &paEventData) {
        auto &eventWatches = paFBMonitoringEntry.mWatchedEventPoints;
        auto it = std::lower_bound(eventWatches.begin(), eventWatches.end(), paPortId, watchEntryComparator);

        if (it != eventWatches.end() && it->getPortId() == paPortId) {
          // the data point is already in the watch list
          return;
        }

        eventWatches.emplace(it, paPortId, paEventData);
      }

      bool removeEventWatch(SFBMonitoringEntry &paFBMonitoringEntry, std::span<const StringId> paPortId) {
        auto &eventWatches = paFBMonitoringEntry.mWatchedEventPoints;
        auto it = std::lower_bound(eventWatches.begin(), eventWatches.end(), paPortId, watchEntryComparator);

        if (it != eventWatches.end() && it->getPortId() == paPortId) {
          eventWatches.erase(it);
          return true;
        }
        return false;
      }

      void appendPortTag(std::string &paResponse, const TNameIdentifier &paPortId) {
        paResponse += "<Port name=\""sv;
        util::join(paPortId.cbegin(), paPortId.cend(), {}, cgNameDelimiter, paResponse);
        paResponse += cgClosingXMLTag;
      }

      void appendDataWatch(std::string &paResponse, CDataWatchEntry &paDataWatchEntry) {
        appendPortTag(paResponse, paDataWatchEntry.getPortId());
        paResponse += "<Data value=\""sv;

        auto start = paResponse.size();
        paDataWatchEntry.mDataBuffer->toString(paResponse);

        if (start != paResponse.size()) {
          switch (paDataWatchEntry.mDataBuffer->getDataTypeID()) {
            case CIEC_ANY::e_ANY:
            case CIEC_ANY::e_WSTRING:
            case CIEC_ANY::e_STRING:
            case CIEC_ANY::e_CHAR:
            case CIEC_ANY::e_WCHAR:
            case CIEC_ANY::e_ARRAY:
            case CIEC_ANY::e_STRUCT: util::transformNonEscapedToEscapedXMLText(paResponse, start); break;
            default: break;
          }
        }
        paResponse += "\" forced=\""sv;
        paResponse += (paDataWatchEntry.mForced) ? "true"sv : "false"sv;
        paResponse += "\"/></Port>"sv;
      }

      void appendEventWatch(std::string &paResponse, CEventWatchEntry &paEventWatchEntry) {
        appendPortTag(paResponse, paEventWatchEntry.getPortId());

        paResponse += "<Data value=\""sv;
        paResponse.append(std::to_string(paEventWatchEntry.mEventDataBuf));
        paResponse += "\"/>\n</Port>"sv;
      }

      enum class EFIElement : uint8_t {
        Resource = 1,
        FB = 2,
        Port = 3,
        Data = 4,
      };

      enum class EFIAttribute : uint8_t {
        Name = 1,
        Value = 2,
        Forced = 3,
      };

      // Element encoder for element indices 1...32
      constexpr uint8_t encodeElement(EFIElement paElem, bool paHasAttr = true) {

        // TODO: Add check for index range
        return static_cast<uint8_t>((paHasAttr ? 0x40U : 0x00U) | (static_cast<uint8_t>(paElem) - 1U));
      }

      // Attribute encoder for attribute indices 1...64
      constexpr uint8_t encodeAttribute(EFIAttribute paAttr) {

        // TODO: Add check for index range
        return static_cast<uint8_t>(static_cast<uint8_t>(paAttr) - 1U);
      }

      std::string getPortName(const TNameIdentifier &paPortID) {
        std::string portName;
        util::join(paPortID.cbegin(), paPortID.cend(), {}, cgNameDelimiter, portName);
        return portName;
      }

      void encodeLiteralSize(std::vector<uint8_t> &paBuffer, size_t valSize) {
        if (valSize <= 8) { // range [1;8]
          paBuffer.push_back(static_cast<uint8_t>(valSize - 1));
        } else if (valSize <= 264) { // range [9;264]
          paBuffer.push_back(0x08);
          paBuffer.push_back(static_cast<uint8_t>(valSize - 9));
        } else { // range [265; 2^32]
          paBuffer.push_back(0x0C);
          size_t encodedSize = valSize - 265;
          paBuffer.push_back(static_cast<uint8_t>((encodedSize >> 24) & 0xFF));
          paBuffer.push_back(static_cast<uint8_t>((encodedSize >> 16) & 0xFF));
          paBuffer.push_back(static_cast<uint8_t>((encodedSize >> 8) & 0xFF));
          paBuffer.push_back(static_cast<uint8_t>(encodedSize));
        }
      }

      void encodeLiteralAttribute(std::vector<uint8_t> &paBuffer,
                                  std::string_view paValue,
                                  EFIAttribute paAttr = EFIAttribute::Name) {
        paBuffer.push_back(encodeAttribute(paAttr));
        if (paValue.empty()) {
          // TODO: 0xF0 or 0xFF
        }
        // TODO: encode first octet of literal string such that WriteToTable can be enabled
        encodeLiteralSize(paBuffer, paValue.size());
        paBuffer.insert(paBuffer.end(), paValue.begin(), paValue.end());
        paBuffer.push_back(0xF0);
      }

      void encodeDataWatch(std::vector<uint8_t> &paBuffer, CDataWatchEntry &paDataWatchEntry) {
        paBuffer.push_back(encodeElement(EFIElement::Port));
        encodeLiteralAttribute(paBuffer, getPortName(paDataWatchEntry.getPortId()));

        paBuffer.push_back(encodeElement(EFIElement::Data));
        paBuffer.push_back(encodeAttribute(EFIAttribute::Value));
        paDataWatchEntry.mDataBuffer->toASN1Binary(paBuffer);

        paBuffer.push_back(encodeAttribute(EFIAttribute::Forced));
        CIEC_BOOL forcedVal{paDataWatchEntry.mForced};
        forcedVal.toASN1Binary(paBuffer);

        paBuffer.push_back(0xFF);
      }

      void encodeEventWatch(std::vector<uint8_t> &paBuffer, CEventWatchEntry &paEventWatchEntry) {
        paBuffer.push_back(encodeElement(EFIElement::Port));
        encodeLiteralAttribute(paBuffer, getPortName(paEventWatchEntry.getPortId()));

        paBuffer.push_back(encodeElement(EFIElement::Data));
        paBuffer.push_back(encodeAttribute(EFIAttribute::Value));
        CIEC_UDINT eventCount = CIEC_UDINT(paEventWatchEntry.mEventDataBuf);
        eventCount.toASN1Binary(paBuffer);

        paBuffer.push_back(0xFF);
      }
    } // namespace

    void CDataWatchEntry::update(const CFunctionBlock &paFB) {
      mDataBuffer->setValue(mDataValueRef);
      mForced = paFB.isForced(mForceIndex);
    }

    void CEventWatchEntry::update() {
      mEventDataBuf = mEventDataRef;
    }
  } // namespace internal

  CMonitoringHandler::CMonitoringHandler(CResource &paResource) : mResource(paResource) {
  }

  EMGMResponse CMonitoringHandler::executeMonitoringCommand(SManagementCMD &paCommand) {
    EMGMResponse retVal = EMGMResponse::UnsupportedCmd;

    switch (paCommand.mCMD) {
      case EMGMCommandType::MonitoringAddWatch: retVal = addWatch(paCommand.mFirstParam); break;
      case EMGMCommandType::MonitoringRemoveWatch: retVal = removeWatch(paCommand.mFirstParam); break;
      case EMGMCommandType::MonitoringReadWatches: retVal = readWatches(paCommand); break;
      case EMGMCommandType::MonitoringForce:
        retVal = mResource.writeValue(paCommand.mFirstParam, paCommand.mAdditionalParams, true);
        break;
      case EMGMCommandType::MonitoringClearForce: retVal = clearForce(paCommand.mFirstParam); break;
      case EMGMCommandType::MonitoringTriggerEvent: retVal = triggerEvent(paCommand.mFirstParam); break;
      case EMGMCommandType::MonitoringResetEventCount: retVal = resetEventCount(paCommand.mFirstParam); break;
      default: break;
    }
    return retVal;
  }

  CFunctionBlock *CMonitoringHandler::getFB(TNameIdentifier &paNameList) {
    auto runner = paNameList.cbegin();
    return mResource.getFB(runner, paNameList.cend());
  }

  CFunctionBlock *CMonitoringHandler::getFB(TNameIdentifier &paNameList,
                                            std::span<const StringId> &paFBNameList,
                                            std::span<const StringId> &paPortNameList) {
    auto runner = paNameList.cbegin();
    CFunctionBlock *fb = mResource.getFB(runner, paNameList.cend());
    if (fb != nullptr) {
      const auto fbLength = static_cast<size_t>(std::distance(paNameList.cbegin(), runner));
      const auto portLength = paNameList.size() - fbLength;
      paFBNameList = std::span<const StringId>(paNameList.begin(), fbLength);
      paPortNameList = std::span<const StringId>(paNameList.begin() + fbLength, portLength);
    }
    return fb;
  }

  EMGMResponse CMonitoringHandler::addWatch(TNameIdentifier &paNameList) {
    EMGMResponse eRetVal = EMGMResponse::NoSuchObject;
    std::span<const StringId> fbNameList;
    std::span<const StringId> portNameList;
    CFunctionBlock *fB = getFB(paNameList, fbNameList, portNameList);

    if (nullptr != fB && !portNameList.empty()) {
      CIEC_ANY *dataVal = fB->getVar(portNameList);
      if (nullptr != dataVal) {
        internal::SFBMonitoringEntry &fbMonitoringEntry(findOrCreateFBMonitoringEntry(fB, fbNameList));
        internal::addDataWatch(fbMonitoringEntry, portNameList, *dataVal);
        eRetVal = EMGMResponse::Ready;
      } else if (portNameList.size() == 1) {
        TEventID eventId = fB->getFBInterfaceSpec().getEIID(portNameList.front());
        if (cgInvalidEventID != eventId) {
          internal::SFBMonitoringEntry &fbMonitoringEntry(findOrCreateFBMonitoringEntry(fB, fbNameList));
          internal::addEventWatch(fbMonitoringEntry, portNameList, fB->getEIMonitorData(eventId));
          eRetVal = EMGMResponse::Ready;
        } else {
          eventId = fB->getFBInterfaceSpec().getEOID(portNameList.front());
          if (cgInvalidEventID != eventId) {
            internal::SFBMonitoringEntry &fbMonitoringEntry(findOrCreateFBMonitoringEntry(fB, fbNameList));
            internal::addEventWatch(fbMonitoringEntry, portNameList, fB->getEOMonitorData(eventId));
            eRetVal = EMGMResponse::Ready;
          }
        }
      }
    }

    return eRetVal;
  }

  EMGMResponse CMonitoringHandler::removeWatch(TNameIdentifier &paNameList) {
    std::span<const StringId> fbNameList;
    std::span<const StringId> portNameList;
    CFunctionBlock *fB = getFB(paNameList, fbNameList, portNameList);
    if (nullptr != fB) {
      auto it =
          std::lower_bound(mFBMonitoringList.begin(), mFBMonitoringList.end(), fB, internal::monitoringEntryComparator);

      if (it != mFBMonitoringList.end() && &it->getFB() == fB) {
        internal::SFBMonitoringEntry &monitoringEntry = *it;
        if (internal::removeDataWatch(monitoringEntry, portNameList) ||
            internal::removeEventWatch(monitoringEntry,
                                       portNameList)) { // if element is not watched, end search and return error

          if (monitoringEntry.mWatchedDataPoints.empty() && (monitoringEntry.mWatchedEventPoints.empty())) {
            mFBMonitoringList.erase(it);
          }
          return EMGMResponse::Ready;
        }
      }
    }
    return EMGMResponse::NoSuchObject;
  }

  EMGMResponse CMonitoringHandler::readWatches(SManagementCMD &paCommand) {
    if (&mResource == &mResource.getParent()) {
      // we are in the device
      for (CFBContainer::TFBContainerList::iterator itRunner = mResource.getChildren().begin();
           itRunner != mResource.getChildren().end(); ++itRunner) {
        static_cast<CResource *>(*itRunner)->getInternal().getMonitoringHandler().readResourceWatches(paCommand);
      }
    } else {
      // we are within a resource
      readResourceWatches(paCommand);
    }

    return EMGMResponse::Ready;
  }

  EMGMResponse CMonitoringHandler::clearForce(TNameIdentifier &paNameList) {
    if (!mResource.setForced(paNameList, false)) {
      return EMGMResponse::NoSuchObject;
    }
    return EMGMResponse::Ready;
  }

  EMGMResponse CMonitoringHandler::triggerEvent(TNameIdentifier &paNameList) {
    EMGMResponse eRetVal = EMGMResponse::NoSuchObject;
    StringId portName = paNameList.back();
    paNameList.pop_back();
    CFunctionBlock *fB = getFB(paNameList);
    if (nullptr != fB) {
      TEventID eventId = fB->getFBInterfaceSpec().getEIID(portName);
      if (cgInvalidEventID != eventId) {
        // only a single event can be triggered simultaneously (until it is executed by ecet!)
        // otherwise the triggerEvent structure needs to be moved to another place!
        mResource.getResourceEventExecution()->startEventChain(TEventEntry(*fB, eventId));
        eRetVal = EMGMResponse::Ready;
      } else {
        eventId = fB->getFBInterfaceSpec().getEOID(portName);
        if (cgInvalidEventID != eventId) {
          fB->sendOutputEvent(eventId, mResource.getResourceEventExecution());
          mResource.getResourceEventExecution()->resumeSelfSuspend();
          eRetVal = EMGMResponse::Ready;
        }
      }
    }
    return eRetVal;
  }

  EMGMResponse CMonitoringHandler::resetEventCount(TNameIdentifier &paNameList) {
    EMGMResponse eRetVal = EMGMResponse::NoSuchObject;
    StringId portName = paNameList.back();
    paNameList.pop_back();
    CFunctionBlock *fB = getFB(paNameList);
    if (nullptr != fB) {
      TEventID eventId = fB->getFBInterfaceSpec().getEIID(portName);
      TForteUInt32 *eventMonitorData = nullptr;

      if (cgInvalidEventID != eventId) {
        eventMonitorData = &fB->getEIMonitorData(eventId);
      } else {
        eventId = fB->getFBInterfaceSpec().getEOID(portName);
        if (cgInvalidEventID != eventId) {
          eventMonitorData = &fB->getEOMonitorData(eventId);
        }
      }
      if (nullptr != eventMonitorData) {
        *eventMonitorData = 0;
        eRetVal = EMGMResponse::Ready;
      }
    }
    return eRetVal;
  }

  internal::SFBMonitoringEntry &
  CMonitoringHandler::findOrCreateFBMonitoringEntry(CFunctionBlock *paFB, std::span<const StringId> paNameList) {
    auto it =
        std::lower_bound(mFBMonitoringList.begin(), mFBMonitoringList.end(), paFB, internal::monitoringEntryComparator);

    if (it != mFBMonitoringList.end() && &it->getFB() == paFB) {
      // the data point is already in the watch list
      return *it;
    }

    std::string fullFBName;
    internal::createFullFBName(fullFBName, paNameList);
    return *mFBMonitoringList.emplace(it, std::move(fullFBName), paFB);
  }

  void CMonitoringHandler::readResourceWatches(SManagementCMD &paCommand) {
    if (paCommand.mMonitorEncoding == SManagementCMD::EMonitorEncoding::FastInfoset) {
      createFastInfosetResponse(paCommand.mMonitorResponse);
    } else {
      createXMLResponse(paCommand.mMonitorResponse);
    }
  }

  void CMonitoringHandler::createXMLResponse(std::string &paResponse) {
    paResponse.clear();
    if (mFBMonitoringList.empty()) {
      return;
    }
    paResponse += "<Resource name=\""sv;
    paResponse += mResource.getInstanceNameId();
    paResponse += internal::cgClosingXMLTag;

    updateMonitoringData();

    for (auto &monitoringEntry : mFBMonitoringList) {
      paResponse += "<FB name=\""sv;
      paResponse += monitoringEntry.getFullFBName();
      paResponse += internal::cgClosingXMLTag;

      // add the data watches
      for (auto &dataWatch : monitoringEntry.mWatchedDataPoints) {
        internal::appendDataWatch(paResponse, dataWatch);
      }

      // add the event watches
      for (auto &eventWatch : monitoringEntry.mWatchedEventPoints) {
        internal::appendEventWatch(paResponse, eventWatch);
      }

      paResponse += "</FB>"sv;
    }
    paResponse += "</Resource>"sv;
  }

  void CMonitoringHandler::createFastInfosetResponse(std::string &paResponse) {
    // TODO: clear might need to be done in another place for the case of multiple watched resources
    paResponse.clear();
    if (mFBMonitoringList.empty()) {
      return;
    }
    std::vector<uint8_t> buffer;
    // TODO: Check buffer reserve size
    buffer.reserve(256);

    buffer.push_back(internal::encodeElement(internal::EFIElement::Resource));
    internal::encodeLiteralAttribute(buffer, mResource.getInstanceName());

    updateMonitoringData();
    for (auto &monitoringEntry : mFBMonitoringList) {
      buffer.push_back(internal::encodeElement(internal::EFIElement::FB));
      internal::encodeLiteralAttribute(buffer, monitoringEntry.getFullFBName());

      for (auto &dataWatch : monitoringEntry.mWatchedDataPoints) {
        internal::encodeDataWatch(buffer, dataWatch);
      }

      for (auto &eventWatch : monitoringEntry.mWatchedEventPoints) {
        internal::encodeEventWatch(buffer, eventWatch);
      }
      // TODO: Check if 0xF0 or 0xFF needed
      buffer.push_back(0xF0);
    }
    // TODO: Terminator, Check if 0xF0 or 0xFF needed
    buffer.push_back(0xFF);

    paResponse.assign(buffer.begin(), buffer.end());
  }

  void CMonitoringHandler::updateMonitoringData() {
    for (auto &monitoringEntry : mFBMonitoringList) {

      for (auto &dataWatch : monitoringEntry.mWatchedDataPoints) {
        dataWatch.update(monitoringEntry.getFB());
      }

      for (auto &eventWatch : monitoringEntry.mWatchedEventPoints) {
        eventWatch.update();
      }
    }
  }
} // namespace forte
