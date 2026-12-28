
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

      struct SFIBuffer {
          std::vector<uint8_t> mData;
          bool mPendingTerminator{false};
      };

      /* Terminator symbol for terminating single element or attribute */
      constexpr uint8_t TERMINATOR_SINGLE = 0xF0;
      /* Terminator symbol for terminating two consecutive elements or attributes */
      constexpr uint8_t TERMINATOR_DOUBLE = 0xFF;

      constexpr uint8_t ELEMENT_WITH_ATTR = 0x40;
      constexpr uint8_t ELEMENT_NO_ATTR = 0x00;

      constexpr uint8_t BITMASK_LENGTH_ENCODING_8BIT = 0x08; // Length Range 9 to 264 bytes
      constexpr uint8_t BITMASK_LENGTH_ENCODING_32BIT = 0x0C; // Length Range 265 to 2^32 bytes
      constexpr size_t LENGTH_LOWER_BOUND_3BIT = 1;
      constexpr size_t LENGTH_LOWER_BOUND_8BIT = 9;
      constexpr size_t LENGTH_LOWER_BOUND_32BIT = 265;

      // Element encoder for element indices 1...32
      constexpr uint8_t encodeElement(EFIElement paElem, bool paHasAttr = true) {
        // TODO: Add check for index range
        return static_cast<uint8_t>((paHasAttr ? ELEMENT_WITH_ATTR : ELEMENT_NO_ATTR) |
                                    (static_cast<uint8_t>(paElem) - 1U));
      }

      // Attribute encoder for attribute indices 1...64
      constexpr uint8_t encodeAttribute(EFIAttribute paAttr) {
        // TODO: Add check for index range
        return static_cast<uint8_t>(static_cast<uint8_t>(paAttr) - 1U);
      }

      /*!
       * Emits Terminator and pushes Double Terminator symbol (0xFF) into the buffer
       * if a Terminator is already emitted. Otherwise, the request is marked as a pending Terminator.
       */
      void emitTerminator(SFIBuffer &paBuffer) {
        if (paBuffer.mPendingTerminator) {
          paBuffer.mData.push_back(TERMINATOR_DOUBLE);
          paBuffer.mPendingTerminator = false;
        } else {
          paBuffer.mPendingTerminator = true;
        }
      }

      /*!
       * Pushes single Terminator symbol into (0xF0) into the buffer
       * if a Terminator is already emitted. Otherwise, no action is taken.
       */
      void pushTerminator(SFIBuffer &paBuffer) {
        if (paBuffer.mPendingTerminator) {
          paBuffer.mData.push_back(TERMINATOR_SINGLE);
          paBuffer.mPendingTerminator = false;
        }
      }

      std::string getPortName(const TNameIdentifier &paPortID) {
        std::string portName;
        util::join(paPortID.cbegin(), paPortID.cend(), {}, cgNameDelimiter, portName);
        return portName;
      }

      void encodeLiteralSize(SFIBuffer &paBuffer, size_t valSize) {
        if (valSize <= LENGTH_LOWER_BOUND_8BIT - 1) { // range [1;8]
          paBuffer.mData.push_back(static_cast<uint8_t>(valSize - LENGTH_LOWER_BOUND_3BIT)); /*  */
        } else if (valSize <= LENGTH_LOWER_BOUND_32BIT - 1) {
          paBuffer.mData.push_back(BITMASK_LENGTH_ENCODING_8BIT);
          paBuffer.mData.push_back(static_cast<uint8_t>(valSize - LENGTH_LOWER_BOUND_8BIT));
        } else {
          paBuffer.mData.push_back(BITMASK_LENGTH_ENCODING_32BIT);
          size_t encodedSize = valSize - LENGTH_LOWER_BOUND_32BIT;
          paBuffer.mData.push_back(static_cast<uint8_t>((encodedSize >> 24) & 0xFF));
          paBuffer.mData.push_back(static_cast<uint8_t>((encodedSize >> 16) & 0xFF));
          paBuffer.mData.push_back(static_cast<uint8_t>((encodedSize >> 8) & 0xFF));
          paBuffer.mData.push_back(static_cast<uint8_t>(encodedSize));
        }
      }

      void
      encodeLiteralAttribute(SFIBuffer &paBuffer, std::string_view paValue, EFIAttribute paAttr = EFIAttribute::Name) {
        paBuffer.mData.push_back(encodeAttribute(paAttr));
        // TODO: encode first octet of literal string such that WriteToTable can be enabled
        encodeLiteralSize(paBuffer, paValue.size());
        paBuffer.mData.insert(paBuffer.mData.end(), paValue.begin(), paValue.end());
      }

      void startElement(SFIBuffer &paBuffer, EFIElement paElement) {
        pushTerminator(paBuffer);
        paBuffer.mData.push_back(encodeElement(paElement));
      }

      void startNamedElement(SFIBuffer &paBuffer, EFIElement paElement, std::string_view paName) {
        startElement(paBuffer, paElement);
        encodeLiteralAttribute(paBuffer, paName);
        emitTerminator(paBuffer);
      }

      void encodeASN1ElementAttribute(SFIBuffer &paBuffer, const CIEC_ANY &paDataValue, EFIAttribute paAttribute) {
        paBuffer.mData.push_back(encodeAttribute(paAttribute));
        paDataValue.toASN1Binary(paBuffer.mData);
      }

      void encodeDataBody(SFIBuffer &paBuffer, const CIEC_ANY &paDataValue, CIEC_BOOL paForced) {
        encodeASN1ElementAttribute(paBuffer, paDataValue, EFIAttribute::Value);
        encodeASN1ElementAttribute(paBuffer, paForced, EFIAttribute::Forced);
        emitTerminator(paBuffer); // Terminates Data Attributes
      }

      void encodeDataElement(SFIBuffer &paBuffer, const CDataWatchEntry &paDataWatchEntry) {
        startElement(paBuffer, EFIElement::Data);
        if (!paDataWatchEntry.mDataBuffer) {
          emitTerminator(paBuffer);
          return;
        }
        encodeDataBody(paBuffer, *paDataWatchEntry.mDataBuffer, CIEC_BOOL{paDataWatchEntry.mForced});
        emitTerminator(paBuffer); // Terminates Data Element
      }

      void encodeDataPort(SFIBuffer &paBuffer, const CDataWatchEntry &paDataWatchEntry) {
        startNamedElement(paBuffer, EFIElement::Port, getPortName(paDataWatchEntry.getPortId()));
        encodeDataElement(paBuffer, paDataWatchEntry);
        emitTerminator(paBuffer); // Terminates Port Element
      }

      void encodeEventBody(SFIBuffer &paBuffer, const CIEC_ANY &paDataValue) {
        encodeASN1ElementAttribute(paBuffer, paDataValue, EFIAttribute::Value);
        emitTerminator(paBuffer); // Terminates Data Attribute
      }

      void encodeEventElement(SFIBuffer &paBuffer, const CEventWatchEntry &paEventWatchEntry) {
        CIEC_UDINT eventCount = CIEC_UDINT{paEventWatchEntry.mEventDataBuf};
        startElement(paBuffer, EFIElement::Data);
        encodeEventBody(paBuffer, eventCount);
        emitTerminator(paBuffer); // Terminates Data Element
      }

      void encodeEventPort(SFIBuffer &paBuffer, const CEventWatchEntry &paEventWatchEntry) {
        startNamedElement(paBuffer, EFIElement::Port, getPortName(paEventWatchEntry.getPortId()));
        encodeEventElement(paBuffer, paEventWatchEntry);
        emitTerminator(paBuffer); // Terminates Port Element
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
    internal::SFIBuffer buffer;
    // TODO: Check buffer reserve size
    buffer.mData.reserve(256);

    internal::startNamedElement(buffer, internal::EFIElement::Resource, mResource.getInstanceName());
    updateMonitoringData();
    for (auto &monitoringEntry : mFBMonitoringList) {
      internal::startNamedElement(buffer, internal::EFIElement::FB, monitoringEntry.getFullFBName());

      for (auto &dataWatch : monitoringEntry.mWatchedDataPoints) {
        internal::encodeDataPort(buffer, dataWatch);
      }
      for (auto &eventWatch : monitoringEntry.mWatchedEventPoints) {
        internal::encodeEventPort(buffer, eventWatch);
      }
      internal::emitTerminator(buffer);
    }
    internal::emitTerminator(buffer);
    internal::pushTerminator(buffer);

    paResponse.assign(buffer.mData.begin(), buffer.mData.end());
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
