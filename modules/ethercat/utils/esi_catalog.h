/*******************************************************************************
 * Copyright (c) 2026 Sichuan Qunyuan Technology Co., Ltd.
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Zijun Tang - initial API and implementation
 *******************************************************************************/

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

class TiXmlDocument;
class TiXmlElement;

namespace forte::eclipse4diac::io::ethercat {

  class EsiCatalog {
    public:
      using DeviceCatalogKey = std::tuple<uint32_t, uint32_t, uint32_t>;
      using ModuleCatalogKey = std::pair<uint32_t, uint32_t>;

      EsiCatalog();
      explicit EsiCatalog(std::string paDevicesFolder);
      ~EsiCatalog();

      EsiCatalog(const EsiCatalog &) = delete;
      EsiCatalog &operator=(const EsiCatalog &) = delete;

      TiXmlElement *resolveDevice(uint32_t paVendorId,
                                  uint32_t paProductCode,
                                  uint32_t paRevisionNo,
                                  std::string &paErrMsg);
      TiXmlElement *resolveModule(uint32_t paVendorId, uint32_t paModuleIdent, std::string &paErrMsg);

      const std::string &vendorForModule(uint32_t paVendorId, uint32_t paModuleIdent) const;

      /** How often an ESI file defines a device key that another file already defines. */
      unsigned deviceDuplicateCount() const {
        return mDeviceDuplicateCount;
      }

      /** How often an ESI file defines a module key that another file already defines. */
      unsigned moduleDuplicateCount() const {
        return mModuleDuplicateCount;
      }

    private:
      void buildIndex();
      void indexEsiFile(const std::string &paFilePath);
      TiXmlDocument *loadDocument(const std::string &paFilePath);
      bool findDeviceInDocument(TiXmlDocument *paDocument,
                                uint32_t paProductCode,
                                uint32_t paRevisionNo,
                                TiXmlElement *&paDeviceElement,
                                std::string &paErrMsg);
      bool findModuleInDocument(TiXmlDocument *paDocument,
                                uint32_t paModuleIdent,
                                TiXmlElement *&paModuleElement,
                                std::string &paErrMsg);

      std::string formatAvailableDeviceRevisions(uint32_t paVendorId, uint32_t paProductCode) const;

      void blockDeviceKey(const DeviceCatalogKey &paKey,
                          const std::string &paFirstPath,
                          const std::string &paSecondPath);
      void blockModuleKey(const ModuleCatalogKey &paKey,
                          const std::string &paFirstPath,
                          const std::string &paSecondPath);

      std::string mDevicesFolder;
      std::map<DeviceCatalogKey, std::string> mDeviceKeyToPath;
      std::map<ModuleCatalogKey, std::string> mModuleKeyToPath;
      std::map<ModuleCatalogKey, std::string> mModuleVendorMap;
      std::map<DeviceCatalogKey, std::pair<std::string, std::string>> mDeviceDuplicatePaths;
      std::map<ModuleCatalogKey, std::pair<std::string, std::string>> mModuleDuplicatePaths;
      std::map<std::string, std::unique_ptr<TiXmlDocument>> mDocuments;
      std::map<DeviceCatalogKey, TiXmlElement *> mDeviceElements;
      std::map<ModuleCatalogKey, TiXmlElement *> mModuleElements;
      unsigned mDeviceDuplicateCount = 0;
      unsigned mModuleDuplicateCount = 0;
  };

} // namespace forte::eclipse4diac::io::ethercat
