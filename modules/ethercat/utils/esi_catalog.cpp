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
 *   Tim Grocki - key ESI catalog by VendorId with ProductCode / ModuleIdent
 *   Moritz Pflaum - fail closed on same-vendor ESI duplicates
 *   Moritz Pflaum - key devices by RevisionNo
 *******************************************************************************/

#include "esi_catalog.h"
#include "esi_xml_utils.h"

#include "forte/util/devlog.h"

#include <cstring>
#include <filesystem>
#include <format>
#include <iterator>
#include <set>
#include <sstream>
#include <tinyxml.h>
#include <unistd.h>

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    const std::string scmEmptyVendor;

    std::string toHex(uint32_t paValue) {
      std::string text;
      std::format_to(std::back_inserter(text), "0x{:08X}", paValue);
      return text;
    }

    std::string resolveDevicesFolder() {
      char exePath[4096];
      const ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
      if (len <= 0) {
        return {};
      }
      exePath[len] = '\0';
      char *lastSlash = strrchr(exePath, '/');
      if (nullptr == lastSlash) {
        return {};
      }
      *lastSlash = '\0';
      return std::string(exePath) + "/devices/";
    }

    std::string duplicateKeyErr(const char *paKind,
                                const std::string &paKeyText,
                                const std::string &paFirstPath,
                                const std::string &paSecondPath) {
      return std::string("ESI ") + paKind + " key blocked (same-vendor duplicate): " + paKeyText + " in " +
             paFirstPath + " and " + paSecondPath;
    }

    std::string deviceKeyText(uint32_t paVendorId, uint32_t paProductCode, uint32_t paRevisionNo) {
      return "VendorId " + toHex(paVendorId) + " ProductCode " + toHex(paProductCode) + " RevisionNo " +
             toHex(paRevisionNo);
    }

    std::string moduleKeyText(uint32_t paVendorId, uint32_t paModuleIdent) {
      return "VendorId " + toHex(paVendorId) + " ModuleIdent " + toHex(paModuleIdent);
    }
  } // namespace

  EsiCatalog::EsiCatalog() {
    mDevicesFolder = resolveDevicesFolder();
    buildIndex();
  }

  EsiCatalog::EsiCatalog(std::string paDevicesFolder) : mDevicesFolder(std::move(paDevicesFolder)) {
    buildIndex();
  }

  EsiCatalog::~EsiCatalog() = default;

  void EsiCatalog::blockDeviceKey(const DeviceCatalogKey &paKey,
                                  const std::string &paFirstPath,
                                  const std::string &paSecondPath) {
    // Copy paths first: callers may pass references into mDeviceKeyToPath.
    const std::string firstPath = paFirstPath;
    const std::string secondPath = paSecondPath;
    mDeviceKeyToPath.erase(paKey);
    mDeviceElements.erase(paKey);
    mDeviceDuplicatePaths[paKey] = {firstPath, secondPath};
  }

  void EsiCatalog::blockModuleKey(const ModuleCatalogKey &paKey,
                                  const std::string &paFirstPath,
                                  const std::string &paSecondPath) {
    // Copy paths first: callers may pass references into mModuleKeyToPath.
    const std::string firstPath = paFirstPath;
    const std::string secondPath = paSecondPath;
    mModuleKeyToPath.erase(paKey);
    mModuleVendorMap.erase(paKey);
    mModuleElements.erase(paKey);
    mModuleDuplicatePaths[paKey] = {firstPath, secondPath};
  }

  void EsiCatalog::buildIndex() {
    if (mDevicesFolder.empty() || !std::filesystem::exists(mDevicesFolder)) {
      if (!mDevicesFolder.empty()) {
        DEVLOG_WARNING("ethercat[EsiCatalog]: ESI folder not found: %s\n", mDevicesFolder.c_str());
      }
      return;
    }

    for (const auto &entry : std::filesystem::directory_iterator(mDevicesFolder)) {
      if (!entry.is_regular_file()) {
        continue;
      }
      const std::string extension = entry.path().extension().string();
      if (!(extension == ".xml" || extension == ".XML")) {
        continue;
      }
      indexEsiFile(entry.path().string());
    }
  }

  void EsiCatalog::indexEsiFile(const std::string &paFilePath) {
    TiXmlDocument doc(paFilePath.c_str());
    if (!doc.LoadFile()) {
      return;
    }
    auto *root = doc.RootElement();
    if (nullptr == root) {
      return;
    }
    auto *descriptions = root->FirstChildElement("Descriptions");
    if (nullptr == descriptions) {
      return;
    }

    uint32_t vendorId = 0;
    bool vendorIdPresent = false;
    std::string vendorName;
    if (auto *vendor = root->FirstChildElement("Vendor")) {
      if (auto *id = vendor->FirstChildElement("Id"); id && id->GetText()) {
        vendorId = parseEcNumber(id->GetText());
        vendorIdPresent = true;
      }
      if (auto *name = vendor->FirstChildElement("Name"); name && name->GetText()) {
        vendorName = name->GetText();
      }
    }
    if (!vendorIdPresent) {
      DEVLOG_ERROR(
          "ethercat[EsiCatalog]: missing <Vendor><Id> in %s, its devices and modules are keyed as VendorId=0\n",
          paFilePath.c_str());
    }

    // A key repeated within one file is no duplicate: the lookup takes the first match in that file.
    std::set<DeviceCatalogKey> seenDeviceKeys;
    std::set<ModuleCatalogKey> seenModuleKeys;

    if (auto *devices = descriptions->FirstChildElement("Devices")) {
      for (auto *device = devices->FirstChildElement("Device"); device != nullptr;
           device = device->NextSiblingElement("Device")) {
        if (auto *type = device->FirstChildElement("Type")) {
          const char *pc = type->Attribute("ProductCode");
          if (pc) {
            const uint32_t productCode = parseEcNumber(pc);
            uint32_t revisionNo = 0;
            if (const char *rev = type->Attribute("RevisionNo"); rev && rev[0] != '\0') {
              revisionNo = parseEcNumber(rev);
            } else {
              DEVLOG_ERROR("ethercat[EsiCatalog]: missing RevisionNo while indexing device ProductCode=0x%08X in %s "
                           "(keyed as RevisionNo=0)\n",
                           productCode, paFilePath.c_str());
            }
            const DeviceCatalogKey key{vendorId, productCode, revisionNo};
            if (!seenDeviceKeys.insert(key).second) {
              continue;
            }
            if (auto blocked = mDeviceDuplicatePaths.find(key); blocked != mDeviceDuplicatePaths.end()) {
              ++mDeviceDuplicateCount;
              const auto &paths = blocked->second;
              DEVLOG_ERROR("ethercat[EsiCatalog]: duplicate device VendorId=0x%08X ProductCode=0x%08X "
                           "RevisionNo=0x%08X in %s (key already blocked; earlier files %s and %s)\n",
                           std::get<0>(key), std::get<1>(key), std::get<2>(key), paFilePath.c_str(),
                           paths.first.c_str(), paths.second.c_str());
            } else if (auto existing = mDeviceKeyToPath.find(key); existing != mDeviceKeyToPath.end()) {
              ++mDeviceDuplicateCount;
              DEVLOG_ERROR("ethercat[EsiCatalog]: duplicate device VendorId=0x%08X ProductCode=0x%08X "
                           "RevisionNo=0x%08X in %s (already indexed from %s)\n",
                           std::get<0>(key), std::get<1>(key), std::get<2>(key), paFilePath.c_str(),
                           existing->second.c_str());
              blockDeviceKey(key, existing->second, paFilePath);
            } else {
              mDeviceKeyToPath[key] = paFilePath;
            }
          }
        }
      }
    }

    if (auto *modules = descriptions->FirstChildElement("Modules")) {
      for (auto *module = modules->FirstChildElement("Module"); module != nullptr;
           module = module->NextSiblingElement("Module")) {
        if (auto *type = module->FirstChildElement("Type")) {
          const char *mi = type->Attribute("ModuleIdent");
          if (mi) {
            const ModuleCatalogKey key{vendorId, parseEcNumber(mi)};
            if (!seenModuleKeys.insert(key).second) {
              continue;
            }
            if (auto blocked = mModuleDuplicatePaths.find(key); blocked != mModuleDuplicatePaths.end()) {
              ++mModuleDuplicateCount;
              const auto &paths = blocked->second;
              DEVLOG_ERROR("ethercat[EsiCatalog]: duplicate module VendorId=0x%08X ModuleIdent=0x%08X in %s "
                           "(key already blocked; earlier files %s and %s)\n",
                           key.first, key.second, paFilePath.c_str(), paths.first.c_str(), paths.second.c_str());
            } else if (auto existing = mModuleKeyToPath.find(key); existing != mModuleKeyToPath.end()) {
              ++mModuleDuplicateCount;
              DEVLOG_ERROR("ethercat[EsiCatalog]: duplicate module VendorId=0x%08X ModuleIdent=0x%08X in %s "
                           "(already indexed from %s)\n",
                           key.first, key.second, paFilePath.c_str(), existing->second.c_str());
              blockModuleKey(key, existing->second, paFilePath);
            } else {
              mModuleKeyToPath[key] = paFilePath;
              mModuleVendorMap[key] = vendorName;
            }
          }
        }
      }
    }
  }

  TiXmlDocument *EsiCatalog::loadDocument(const std::string &paFilePath) {
    if (auto existing = mDocuments.find(paFilePath); existing != mDocuments.end()) {
      return existing->second.get();
    }
    auto doc = std::make_unique<TiXmlDocument>(paFilePath.c_str());
    if (!doc->LoadFile()) {
      return nullptr;
    }
    auto *rawDoc = doc.get();
    mDocuments.emplace(paFilePath, std::move(doc));
    return rawDoc;
  }

  std::string EsiCatalog::formatAvailableDeviceRevisions(uint32_t paVendorId, uint32_t paProductCode) const {
    std::ostringstream out;
    bool first = true;
    for (const auto &entry : mDeviceKeyToPath) {
      const auto &key = entry.first;
      if (std::get<0>(key) == paVendorId && std::get<1>(key) == paProductCode) {
        if (!first) {
          out << ", ";
        }
        first = false;
        out << "0x" << std::hex << std::get<2>(key);
      }
    }
    return out.str();
  }

  bool EsiCatalog::findDeviceInDocument(TiXmlDocument *paDocument,
                                        uint32_t paProductCode,
                                        uint32_t paRevisionNo,
                                        TiXmlElement *&paDeviceElement,
                                        std::string &paErrMsg) {
    if (nullptr == paDocument || nullptr == paDocument->RootElement()) {
      paErrMsg = "Invalid ESI XML root";
      return false;
    }
    auto *descriptions = paDocument->RootElement()->FirstChildElement("Descriptions");
    auto *devices = descriptions ? descriptions->FirstChildElement("Devices") : nullptr;
    if (nullptr == devices) {
      paErrMsg = "No Devices section in ESI";
      return false;
    }
    for (auto *device = devices->FirstChildElement("Device"); device; device = device->NextSiblingElement("Device")) {
      auto *type = device->FirstChildElement("Type");
      if (!type) {
        continue;
      }
      const char *pc = type->Attribute("ProductCode");
      if (!(pc && parseEcNumber(pc) == paProductCode)) {
        continue;
      }
      uint32_t revisionNo = 0;
      if (const char *rev = type->Attribute("RevisionNo"); rev && rev[0] != '\0') {
        revisionNo = parseEcNumber(rev);
      }
      if (revisionNo == paRevisionNo) {
        paDeviceElement = device;
        return true;
      }
    }
    paErrMsg = std::string("Device ProductCode ") + std::to_string(paProductCode) + " RevisionNo " +
               std::to_string(paRevisionNo) + " not found in ESI";
    return false;
  }

  bool EsiCatalog::findModuleInDocument(TiXmlDocument *paDocument,
                                        uint32_t paModuleIdent,
                                        TiXmlElement *&paModuleElement,
                                        std::string &paErrMsg) {
    if (nullptr == paDocument || nullptr == paDocument->RootElement()) {
      paErrMsg = "Invalid ESI XML root";
      return false;
    }
    auto *descriptions = paDocument->RootElement()->FirstChildElement("Descriptions");
    auto *modules = descriptions ? descriptions->FirstChildElement("Modules") : nullptr;
    if (nullptr == modules) {
      paErrMsg = "No Modules section in ESI";
      return false;
    }
    for (auto *module = modules->FirstChildElement("Module"); module; module = module->NextSiblingElement("Module")) {
      auto *type = module->FirstChildElement("Type");
      if (!type) {
        continue;
      }
      const char *mi = type->Attribute("ModuleIdent");
      if (mi && parseEcNumber(mi) == paModuleIdent) {
        paModuleElement = module;
        return true;
      }
    }
    paErrMsg = std::string("ModuleIdent ") + std::to_string(paModuleIdent) + " not found in ESI";
    return false;
  }

  TiXmlElement *
  EsiCatalog::resolveDevice(uint32_t paVendorId, uint32_t paProductCode, uint32_t paRevisionNo, std::string &paErrMsg) {
    const DeviceCatalogKey key{paVendorId, paProductCode, paRevisionNo};
    if (auto blocked = mDeviceDuplicatePaths.find(key); blocked != mDeviceDuplicatePaths.end()) {
      paErrMsg = duplicateKeyErr("device", deviceKeyText(paVendorId, paProductCode, paRevisionNo),
                                 blocked->second.first, blocked->second.second);
      DEVLOG_ERROR("ethercat[EsiCatalog]: %s\n", paErrMsg.c_str());
      return nullptr;
    }
    if (auto cached = mDeviceElements.find(key); cached != mDeviceElements.end()) {
      return cached->second;
    }

    auto pathIt = mDeviceKeyToPath.find(key);
    if (pathIt == mDeviceKeyToPath.end()) {
      paErrMsg = "No ESI entry for " + deviceKeyText(paVendorId, paProductCode, paRevisionNo);
      if (const std::string available = formatAvailableDeviceRevisions(paVendorId, paProductCode); !available.empty()) {
        paErrMsg += "; available RevisionNo for this VendorId/ProductCode: " + available;
        if (paRevisionNo == 0) {
          // Config.RevisionNo 0 with non-zero ESI revisions usually means an outdated
          // type import (IDE without RevisionNo in ECDeviceConfig) — hint re-import.
          paErrMsg += "; Config.RevisionNo is 0 (re-import device types after updating the IDE)";
        }
      }
      return nullptr;
    }

    TiXmlDocument *doc = loadDocument(pathIt->second);
    if (nullptr == doc) {
      paErrMsg = std::string("Failed to load ESI file: ") + pathIt->second;
      return nullptr;
    }

    TiXmlElement *deviceElement = nullptr;
    if (!findDeviceInDocument(doc, paProductCode, paRevisionNo, deviceElement, paErrMsg)) {
      return nullptr;
    }

    mDeviceElements[key] = deviceElement;
    return deviceElement;
  }

  TiXmlElement *EsiCatalog::resolveModule(uint32_t paVendorId, uint32_t paModuleIdent, std::string &paErrMsg) {
    const ModuleCatalogKey key{paVendorId, paModuleIdent};
    if (auto blocked = mModuleDuplicatePaths.find(key); blocked != mModuleDuplicatePaths.end()) {
      paErrMsg = duplicateKeyErr("module", moduleKeyText(paVendorId, paModuleIdent), blocked->second.first,
                                 blocked->second.second);
      DEVLOG_ERROR("ethercat[EsiCatalog]: %s\n", paErrMsg.c_str());
      return nullptr;
    }
    if (auto cached = mModuleElements.find(key); cached != mModuleElements.end()) {
      return cached->second;
    }

    auto pathIt = mModuleKeyToPath.find(key);
    if (pathIt == mModuleKeyToPath.end()) {
      paErrMsg = "No ESI file for " + moduleKeyText(paVendorId, paModuleIdent);
      return nullptr;
    }

    TiXmlDocument *doc = loadDocument(pathIt->second);
    if (nullptr == doc) {
      paErrMsg = std::string("Failed to load ESI file: ") + pathIt->second;
      return nullptr;
    }

    TiXmlElement *moduleElement = nullptr;
    if (!findModuleInDocument(doc, paModuleIdent, moduleElement, paErrMsg)) {
      return nullptr;
    }

    mModuleElements[key] = moduleElement;
    return moduleElement;
  }

  const std::string &EsiCatalog::vendorForModule(uint32_t paVendorId, uint32_t paModuleIdent) const {
    auto it = mModuleVendorMap.find(ModuleCatalogKey{paVendorId, paModuleIdent});
    return it != mModuleVendorMap.end() ? it->second : scmEmptyVendor;
  }

} // namespace forte::eclipse4diac::io::ethercat
