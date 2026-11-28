/*******************************************************************************
 * Copyright (c) 2026 Sichuan Qunyuan Technology Co., Ltd., MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Zijun Tang - initial API and implementation
 *   Tim Grocki - take sync managers from the ESI
 *   Moritz Pflaum - ignore PDOs whose Sm is not a sync manager index
 *******************************************************************************/

#include "esi_io_configurator.h"

#include "../device/ec_device.h"
#include "../device/ec_module.h"
#include "../handler/bus.h"
#include "../types/ECDevice.h"
#include "../types/ECModule.h"
#include "ecrt.h"
#include "esi_xml_utils.h"
#include "forte/util/criticalregion.h"
#include "forte/util/devlog.h"

#include <optional>
#include <string>
#include <tinyxml.h>
#include <vector>

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    const char *const scmBusAlreadyStarted = "EtherCAT bus already started, process data cannot be changed";
    const char *const scmParentNotConfigured = "Parent EtherCAT device is not configured";

    struct EsiPdoEntry {
      uint16_t mIndex;
      uint8_t mSubIndex;
      uint8_t mBitLength;
    };

    struct EsiPdo {
      uint16_t mIndex;
      SyncDir mDir;
      uint8_t mSmIndex;
      std::vector<EsiPdoEntry> mEntries;
    };

    void applyVendorModulePdoEntryIndexCorrection(const std::string &paVendorName, uint16_t &paEntryIndex) {
      if (paVendorName == "SiChuan Odot Automation System Co.,Ltd.") {
        paEntryIndex = static_cast<uint16_t>(paEntryIndex + 1U);
      } else if (paVendorName == "Inovance") {
        paEntryIndex = static_cast<uint16_t>(paEntryIndex - 1U);
      }
    }

    const char *childText(const TiXmlElement *paElement, const char *paName) {
      const TiXmlElement *child = paElement->FirstChildElement(paName);
      return (child != nullptr) ? child->GetText() : nullptr;
    }

    /** IgH treats index 0 as a gap in the PDO mapping and as the end of a registration list. */
    bool isPadding(const EsiPdoEntry &paEntry) {
      return paEntry.mIndex == 0;
    }

    /** Reads the Sm attribute of paPdo (xs:int in the ESI schema: optional sign, decimal digits, surrounding
     *  whitespace allowed). Returns no value if Sm is missing, not such a number, has a minus sign or is not below
     *  EC_MAX_SYNC_MANAGERS; such a PDO is not part of the process image.
     */
    std::optional<uint8_t> parseSyncManagerIndex(const TiXmlElement *paPdo) {
      const char *sm = paPdo->Attribute("Sm");
      if (sm == nullptr) {
        return std::nullopt;
      }
      std::string text(sm);
      const auto first = text.find_first_not_of(" \t\r\n");
      if (first == std::string::npos) {
        return std::nullopt;
      }
      text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
      if (text.front() == '+') {
        text.erase(0, 1);
      }
      if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
        return std::nullopt;
      }
      const auto firstNonZero = text.find_first_not_of('0');
      text = (firstNonZero == std::string::npos) ? "0" : text.substr(firstNonZero);
      if (text.size() > 2) {
        return std::nullopt;
      }
      const unsigned long value = std::stoul(text);
      if (value >= EC_MAX_SYNC_MANAGERS) {
        return std::nullopt;
      }
      return static_cast<uint8_t>(value);
    }

    /** Selects PDOs like the IDE's ESI import, so that the n-th non-padding entry of a direction belongs to IN_n/OUT_n:
     *  every PDO with a usable Sm attribute (see parseSyncManagerIndex()) is taken, on any sync manager. The IDE must
     *  apply the same rule, otherwise the PDO entry count check fails or the pins are shifted.
     */
    void readPdos(const TiXmlElement *paElement, const char *paPdoType, SyncDir paDir, std::vector<EsiPdo> &paPdos) {
      for (const TiXmlElement *pdoElement = paElement->FirstChildElement(paPdoType); pdoElement != nullptr;
           pdoElement = pdoElement->NextSiblingElement(paPdoType)) {
        const std::optional<uint8_t> smIndex = parseSyncManagerIndex(pdoElement);
        if (!smIndex) {
          continue;
        }

        EsiPdo pdo{static_cast<uint16_t>(parseEcNumber(childText(pdoElement, "Index"))), paDir, *smIndex, {}};
        for (const TiXmlElement *entry = pdoElement->FirstChildElement("Entry"); entry != nullptr;
             entry = entry->NextSiblingElement("Entry")) {
          pdo.mEntries.push_back({static_cast<uint16_t>(parseEcNumber(childText(entry, "Index"))),
                                  static_cast<uint8_t>(parseEcNumber(childText(entry, "SubIndex"))),
                                  static_cast<uint8_t>(parseEcNumber(childText(entry, "BitLen")))});
        }
        paPdos.push_back(std::move(pdo));
      }
    }

    /** Inputs (TxPdo) come first, matching the order of the FB's IN_x and OUT_x pins. */
    std::vector<EsiPdo> readDefaultPdos(const TiXmlElement *paElement) {
      std::vector<EsiPdo> pdos;
      readPdos(paElement, "TxPdo", SyncDir::In, pdos);
      readPdos(paElement, "RxPdo", SyncDir::Out, pdos);
      return pdos;
    }

    bool checkMappingCount(const std::vector<EsiPdo> &paPdos, size_t paNumIn, size_t paNumOut, std::string &paErrMsg) {
      size_t numIn = 0;
      size_t numOut = 0;
      for (const EsiPdo &pdo : paPdos) {
        for (const EsiPdoEntry &entry : pdo.mEntries) {
          if (!isPadding(entry)) {
            ++((pdo.mDir == SyncDir::In) ? numIn : numOut);
          }
        }
      }
      if (numIn != paNumIn || numOut != paNumOut) {
        paErrMsg = "ESI defines " + std::to_string(numIn) + " input and " + std::to_string(numOut) +
                   " output PDO entries, but the FB has " + std::to_string(paNumIn) + " and " +
                   std::to_string(paNumOut);
        return false;
      }
      return true;
    }

    /** A 1-bit entry can sit at any bit of the domain (IgH reports its bit position), wider entries must be byte
     *  aligned and have the size of an IO type. */
    bool isMappable(uint8_t paBitLength, unsigned int paSyncBitOffset) {
      if (paBitLength == 1) {
        return true;
      }
      return (paSyncBitOffset % 8 == 0) &&
             (paBitLength == 8 || paBitLength == 16 || paBitLength == 32 || paBitLength == 64);
    }

    /** A 1-bit entry takes one whole byte (0 or 1) in the process image of the device. */
    uint16_t imageBytes(uint8_t paBitLength) {
      return static_cast<uint16_t>((paBitLength + 7U) / 8U);
    }

    /** The caller must hold the model mutex. */
    void addProcessData(ECDeviceModel &paModel, ECBusDeviceHandler &paHandler, const std::vector<EsiPdo> &paPdos) {
      uint16_t imageSize[2] = {0, 0};
      std::vector<ECBusDeviceHandler::ProcessDataEntry> entries;

      for (const EsiPdo &pdo : paPdos) {
        const size_t dir = (pdo.mDir == SyncDir::In) ? 0 : 1;
        if (!paModel.addPdo(pdo.mIndex, pdo.mDir, pdo.mSmIndex)) {
          continue;
        }
        for (const EsiPdoEntry &entry : pdo.mEntries) {
          // Bit offset of this entry inside its sync manager: the entries added before it on the same sync manager.
          const unsigned int syncBitOffset = paModel.syncBitLength(pdo.mSmIndex);
          paModel.addPdoEntry(pdo.mIndex, entry.mIndex, entry.mSubIndex, entry.mBitLength);
          if (!isPadding(entry)) {
            const size_t regIndex = paModel.addEntryReg();
            const bool mappable = isMappable(entry.mBitLength, syncBitOffset);
            entries.push_back({(pdo.mDir == SyncDir::In) ? forte::io::IOMapper::In : forte::io::IOMapper::Out,
                               entry.mIndex,
                               entry.mSubIndex,
                               entry.mBitLength,
                               imageSize[dir],
                               mappable,
                               regIndex});
            if (mappable) {
              imageSize[dir] = static_cast<uint16_t>(imageSize[dir] + imageBytes(entry.mBitLength));
            }
          }
        }
      }

      paHandler.initBuffer(imageSize[1], imageSize[0]);
      paHandler.mProcessDataEntries = std::move(entries);
      paHandler.mProcessDataConfigured = true;
    }

    template<typename FB>
    void mapProcessDataEntries(ECBusDeviceHandler &paHandler, FB &paFB) {
      if (!paHandler.mProcessDataConfigured) {
        return;
      }
      const std::vector<ECBusDeviceHandler::ProcessDataEntry> &entries = paHandler.mProcessDataEntries;
      if (entries.size() != paFB.numInMappings() + paFB.numOutMappings()) {
        DEVLOG_ERROR("ethercat[EsiIoConfigurator]: Device %zu has %zu PDO entries, but the FB has %zu pins.\n",
                     paHandler.index(), entries.size(), paFB.numInMappings() + paFB.numOutMappings());
        return;
      }

      for (size_t i = 0; i < entries.size(); ++i) {
        const auto *idVar = static_cast<const CIEC_WSTRING *>(paFB.mappingDi(static_cast<TPortId>(i)));
        const char *idText = idVar->getValue();
        if (nullptr == idText || idText[0] == '\0') {
          continue;
        }

        const ECBusDeviceHandler::ProcessDataEntry &entry = entries[i];
        if (!entry.mMappable) {
          DEVLOG_ERROR("ethercat[EsiIoConfigurator]: PDO entry 0x%04X:%02X (%u bit) of device %zu is not byte aligned "
                       "or has no matching IO type, '%s' is not mapped.\n",
                       static_cast<unsigned int>(entry.mIndex), static_cast<unsigned int>(entry.mSubIndex),
                       static_cast<unsigned int>(entry.mBitLength), paHandler.index(), idText);
          continue;
        }

        std::string handleId{idText};
        ECBusHandler::HandleDescriptor desc(handleId,
                                            entry.mDirection,
                                            paHandler.index(),
                                            entry.mImageOffset,
                                            entry.mBitLength,
                                            entry.mIndex,
                                            entry.mSubIndex,
                                            entry.mEntryRegIndex);
        paFB.registerMappedHandle(desc);
      }
    }

  } // namespace

  EsiIoConfigurator::EsiIoConfigurator(EsiCatalog &paCatalog) : mCatalog(paCatalog) {}

  bool EsiIoConfigurator::configureDevice(uint32_t paVendorId,
                                          uint32_t paProductCode,
                                          ECDeviceHandler *paDeviceHandler,
                                          FORTE_ECDevice &paDevice,
                                          std::string &paErrMsg) {
    TiXmlElement *deviceElement = mCatalog.resolveDevice(paVendorId, paProductCode, paErrMsg);
    if (nullptr == deviceElement) {
      return false;
    }

    const std::vector<EsiPdo> pdos = readDefaultPdos(deviceElement);
    if (!checkMappingCount(pdos, paDevice.numInMappings(), paDevice.numOutMappings(), paErrMsg)) {
      DEVLOG_ERROR("ethercat[EsiIoConfigurator]: Device %zu (VendorId 0x%08X ProductCode 0x%08X): %s.\n",
                   paDeviceHandler->index(), paVendorId, paProductCode, paErrMsg.c_str());
      return false;
    }

    if (paDeviceHandler->mProcessDataConfigured) {
      return true;
    }

    ECDeviceModel &model = paDeviceHandler->mECDeviceModel;
    util::CCriticalRegion criticalRegion(model.mMutex);
    if (model.mFrozen) {
      paErrMsg = scmBusAlreadyStarted;
      return false;
    }

    if (paDeviceHandler->mDeviceType == ECBusDeviceHandler::DeviceType::ECCoupler) {
      if (const TiXmlElement *slots = deviceElement->FirstChildElement("Slots")) {
        model.mSlotIndexInc = parseEcNumber(slots->Attribute("SlotIndexIncrement"));
        model.mSlotPdoInc = parseEcNumber(slots->Attribute("SlotPdoIncrement"));
      }
    }

    uint8_t smIndex = 0;
    for (const TiXmlElement *sm = deviceElement->FirstChildElement("Sm"); sm != nullptr;
         sm = sm->NextSiblingElement("Sm"), ++smIndex) {
      const char *smText = sm->GetText();
      if (nullptr == smText) {
        continue;
      }
      const std::string smType{smText};
      if (smType == "Outputs" || smType == "Inputs") {
        model.addSync(smIndex, smType == "Outputs" ? SyncDir::Out : SyncDir::In);
      }
    }

    addProcessData(model, *paDeviceHandler, pdos);
    return true;
  }

  bool EsiIoConfigurator::configureModule(uint32_t paVendorId,
                                          uint32_t paModuleIdent,
                                          ECDeviceHandler *paDeviceHandler,
                                          ECModuleHandler *paModuleHandler,
                                          FORTE_ECModule &paModule,
                                          std::string &paErrMsg) {
    TiXmlElement *moduleElement = mCatalog.resolveModule(paVendorId, paModuleIdent, paErrMsg);
    if (nullptr == moduleElement) {
      return false;
    }

    std::vector<EsiPdo> pdos = readDefaultPdos(moduleElement);
    if (!checkMappingCount(pdos, paModule.numInMappings(), paModule.numOutMappings(), paErrMsg)) {
      DEVLOG_ERROR("ethercat[EsiIoConfigurator]: Module %zu (VendorId 0x%08X ModuleIdent 0x%08X): %s.\n",
                   paModuleHandler->index(), paVendorId, paModuleIdent, paErrMsg.c_str());
      return false;
    }

    if (paModuleHandler->mProcessDataConfigured) {
      return true;
    }
    if (!paDeviceHandler->mProcessDataConfigured) {
      paErrMsg = scmParentNotConfigured;
      return false;
    }

    ECDeviceModel &model = paDeviceHandler->mECDeviceModel;
    util::CCriticalRegion criticalRegion(model.mMutex);
    if (model.mFrozen) {
      paErrMsg = scmBusAlreadyStarted;
      return false;
    }

    const std::string &vendorName = mCatalog.vendorForModule(paVendorId, paModuleIdent);
    const uint32_t slot = paModuleHandler->slot();
    for (EsiPdo &pdo : pdos) {
      pdo.mIndex = static_cast<uint16_t>(pdo.mIndex + model.mSlotPdoInc * slot);
      for (EsiPdoEntry &entry : pdo.mEntries) {
        if (isPadding(entry)) {
          continue;
        }
        applyVendorModulePdoEntryIndexCorrection(vendorName, entry.mIndex);
        entry.mIndex = static_cast<uint16_t>(entry.mIndex + model.mSlotIndexInc * slot);
      }
    }

    addProcessData(model, *paModuleHandler, pdos);
    return true;
  }

  void EsiIoConfigurator::mapDeviceIOHandles(ECDeviceHandler *paDeviceHandler, FORTE_ECDevice &paDevice) {
    mapProcessDataEntries(*paDeviceHandler, paDevice);
  }

  void EsiIoConfigurator::mapModuleIOHandles(ECModuleHandler *paModuleHandler, FORTE_ECModule &paModule) {
    mapProcessDataEntries(*paModuleHandler, paModule);
  }

} // namespace forte::eclipse4diac::io::ethercat
