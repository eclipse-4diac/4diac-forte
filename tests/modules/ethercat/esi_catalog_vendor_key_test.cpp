/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - unit tests for VendorId-keyed ESI catalog
 *   Moritz Pflaum - tests for missing Vendor Id, vendor-scoped module lookup,
 *                   and fail-closed same-vendor duplicates
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "esi_catalog.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <tinyxml.h>
#include <unistd.h>

using forte::eclipse4diac::io::ethercat::EsiCatalog;

namespace {

  constexpr uint32_t kVendorA = 0xAAu;
  constexpr uint32_t kVendorB = 0xBBu;
  constexpr uint32_t kVendorZero = 0u;
  constexpr uint32_t kSharedProductCode = 0x1234u;
  constexpr uint32_t kSharedRevisionNo = 0x1u;
  constexpr uint32_t kSharedModuleIdent = 0x56u;

  // ESI number notation, e.g. #x1234
  std::string esiHex(uint32_t paValue) {
    std::ostringstream text;
    text << "#x" << std::hex << std::uppercase << paValue;
    return text.str();
  }

  // std::nullopt writes a <Vendor> without <Id>
  std::string deviceFixture(std::optional<uint32_t> paVendorId, const char *paVendorName, const char *paTypeName) {
    const std::string vendorIdElement = paVendorId ? "    <Id>" + esiHex(*paVendorId) + "</Id>\n" : std::string();
    return std::string("<?xml version=\"1.0\" ?>\n"
                       "<EtherCATInfo>\n"
                       "  <Vendor>\n") +
           vendorIdElement + "    <Name>" + paVendorName +
           "</Name>\n"
           "  </Vendor>\n"
           "  <Descriptions>\n"
           "    <Devices>\n"
           "      <Device>\n"
           "        <Type ProductCode=\"" +
           esiHex(kSharedProductCode) + "\" RevisionNo=\"#x1\">" + paTypeName +
           "</Type>\n"
           "        <Name><![CDATA[" +
           paTypeName +
           "]]></Name>\n"
           "      </Device>\n"
           "    </Devices>\n"
           "    <Modules>\n"
           "      <Module>\n"
           "        <Type ModuleIdent=\"" +
           esiHex(kSharedModuleIdent) + "\">" + paTypeName +
           "Mod</Type>\n"
           "        <Name><![CDATA[" +
           paTypeName +
           " module]]></Name>\n"
           "      </Module>\n"
           "    </Modules>\n"
           "  </Descriptions>\n"
           "</EtherCATInfo>\n";
  }

  // Two revisions of one device and two entries of one module in one file
  std::string revisionsFixture(uint32_t paVendorId) {
    return std::string("<?xml version=\"1.0\" ?>\n"
                       "<EtherCATInfo>\n"
                       "  <Vendor><Id>") +
           esiHex(paVendorId) +
           "</Id><Name>VendorA</Name></Vendor>\n"
           "  <Descriptions>\n"
           "    <Devices>\n"
           "      <Device><Type ProductCode=\"" +
           esiHex(kSharedProductCode) +
           "\" RevisionNo=\"#x1\">Rev1</Type></Device>\n"
           "      <Device><Type ProductCode=\"" +
           esiHex(kSharedProductCode) +
           "\" RevisionNo=\"#x2\">Rev2</Type></Device>\n"
           "    </Devices>\n"
           "    <Modules>\n"
           "      <Module><Type ModuleIdent=\"" +
           esiHex(kSharedModuleIdent) +
           "\">Rev1Mod</Type></Module>\n"
           "      <Module><Type ModuleIdent=\"" +
           esiHex(kSharedModuleIdent) +
           "\">Rev2Mod</Type></Module>\n"
           "    </Modules>\n"
           "  </Descriptions>\n"
           "</EtherCATInfo>\n";
  }

  void writeFile(const std::filesystem::path &paPath, const std::string &paContents) {
    std::ofstream out(paPath, std::ios::binary | std::ios::trunc);
    BOOST_REQUIRE(out.good());
    out << paContents;
    out.close();
  }

  const char *typeNameOf(TiXmlElement *paElement) {
    BOOST_REQUIRE(paElement != nullptr);
    auto *type = paElement->FirstChildElement("Type");
    BOOST_REQUIRE(type != nullptr);
    BOOST_REQUIRE(type->GetText() != nullptr);
    return type->GetText();
  }

  struct TempDevicesDir {
      std::filesystem::path mPath;

      TempDevicesDir() {
        mPath = std::filesystem::temp_directory_path() / ("forte_esi_catalog_" + std::to_string(::getpid()));
        std::filesystem::remove_all(mPath);
        std::filesystem::create_directories(mPath);
      }

      ~TempDevicesDir() {
        std::error_code ec;
        std::filesystem::remove_all(mPath, ec);
      }
  };

} // namespace

BOOST_AUTO_TEST_SUITE(EtherCAT_EsiCatalog_VendorKey)

BOOST_AUTO_TEST_CASE(DifferentVendorsSameProductCodeBothResolve) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "vendor_a.xml", deviceFixture(kVendorA, "VendorA", "DeviceA"));
  writeFile(dir.mPath / "vendor_b.xml", deviceFixture(kVendorB, "VendorB", "DeviceB"));

  EsiCatalog catalog(dir.mPath.string());
  std::string err;

  auto *deviceA = catalog.resolveDevice(kVendorA, kSharedProductCode, kSharedRevisionNo, err);
  BOOST_REQUIRE(deviceA != nullptr);
  BOOST_TEST(std::string(typeNameOf(deviceA)) == "DeviceA");

  err.clear();
  auto *deviceB = catalog.resolveDevice(kVendorB, kSharedProductCode, kSharedRevisionNo, err);
  BOOST_REQUIRE(deviceB != nullptr);
  BOOST_TEST(std::string(typeNameOf(deviceB)) == "DeviceB");

  err.clear();
  auto *moduleA = catalog.resolveModule(kVendorA, kSharedModuleIdent, err);
  BOOST_REQUIRE(moduleA != nullptr);
  BOOST_TEST(std::string(typeNameOf(moduleA)) == "DeviceAMod");
  BOOST_TEST(catalog.vendorForModule(kVendorA, kSharedModuleIdent) == "VendorA");

  err.clear();
  auto *moduleB = catalog.resolveModule(kVendorB, kSharedModuleIdent, err);
  BOOST_REQUIRE(moduleB != nullptr);
  BOOST_TEST(std::string(typeNameOf(moduleB)) == "DeviceBMod");
  BOOST_TEST(catalog.vendorForModule(kVendorB, kSharedModuleIdent) == "VendorB");

  BOOST_TEST(catalog.deviceDuplicateCount() == 0u);
  BOOST_TEST(catalog.moduleDuplicateCount() == 0u);
}

BOOST_AUTO_TEST_CASE(SameVendorDuplicateBlocksResolve) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "a_first.xml", deviceFixture(kVendorA, "VendorA", "First"));
  writeFile(dir.mPath / "b_second.xml", deviceFixture(kVendorA, "VendorA", "Second"));

  EsiCatalog catalog(dir.mPath.string());
  BOOST_TEST(catalog.deviceDuplicateCount() == 1u);
  BOOST_TEST(catalog.moduleDuplicateCount() == 1u);

  std::string err;
  BOOST_TEST(catalog.resolveDevice(kVendorA, kSharedProductCode, kSharedRevisionNo, err) == nullptr);
  BOOST_TEST(!err.empty());
  BOOST_TEST(err.find("blocked") != std::string::npos);
  BOOST_TEST(err.find("a_first.xml") != std::string::npos);
  BOOST_TEST(err.find("b_second.xml") != std::string::npos);

  err.clear();
  BOOST_TEST(catalog.resolveModule(kVendorA, kSharedModuleIdent, err) == nullptr);
  BOOST_TEST(!err.empty());
  BOOST_TEST(err.find("blocked") != std::string::npos);
  BOOST_TEST(err.find("a_first.xml") != std::string::npos);
  BOOST_TEST(err.find("b_second.xml") != std::string::npos);
  BOOST_TEST(catalog.vendorForModule(kVendorA, kSharedModuleIdent).empty());
}

// Distinct RevisionNo values in one file are different device keys. A repeated
// module ident in the same file is still one key (first match wins).
BOOST_AUTO_TEST_CASE(SameKeyWithinOneFileIsNoDuplicate) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "revisions.xml", revisionsFixture(kVendorA));

  EsiCatalog catalog(dir.mPath.string());
  BOOST_TEST(catalog.deviceDuplicateCount() == 0u);
  BOOST_TEST(catalog.moduleDuplicateCount() == 0u);

  std::string err;
  auto *rev1 = catalog.resolveDevice(kVendorA, kSharedProductCode, kSharedRevisionNo, err);
  BOOST_REQUIRE(rev1 != nullptr);
  BOOST_TEST(std::string(typeNameOf(rev1)) == "Rev1");

  err.clear();
  auto *rev2 = catalog.resolveDevice(kVendorA, kSharedProductCode, 0x2u, err);
  BOOST_REQUIRE(rev2 != nullptr);
  BOOST_TEST(std::string(typeNameOf(rev2)) == "Rev2");

  err.clear();
  auto *module = catalog.resolveModule(kVendorA, kSharedModuleIdent, err);
  BOOST_REQUIRE(module != nullptr);
  BOOST_TEST(std::string(typeNameOf(module)) == "Rev1Mod");
}

// A key that another file repeats several times counts as one duplicate, in either indexing order.
BOOST_AUTO_TEST_CASE(KeyRepeatedInAnotherFileCountsOnce) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "single.xml", deviceFixture(kVendorA, "VendorA", "Single"));
  writeFile(dir.mPath / "revisions.xml", revisionsFixture(kVendorA));

  EsiCatalog catalog(dir.mPath.string());
  BOOST_TEST(catalog.deviceDuplicateCount() == 1u);
  BOOST_TEST(catalog.moduleDuplicateCount() == 1u);
}

// An ESI file without <Vendor><Id> is indexed under VendorId 0 and does not
// resolve for a real vendor id.
BOOST_AUTO_TEST_CASE(FileWithoutVendorIdIsKeyedAsVendorZero) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "vendor_a.xml", deviceFixture(kVendorA, "VendorA", "DeviceA"));
  writeFile(dir.mPath / "missing_id.xml", deviceFixture(std::nullopt, "MissingId", "Orphan"));

  EsiCatalog catalog(dir.mPath.string());
  std::string err;

  auto *good = catalog.resolveDevice(kVendorA, kSharedProductCode, kSharedRevisionNo, err);
  BOOST_REQUIRE(good != nullptr);
  BOOST_TEST(std::string(typeNameOf(good)) == "DeviceA");

  err.clear();
  auto *orphaned = catalog.resolveDevice(kVendorZero, kSharedProductCode, kSharedRevisionNo, err);
  BOOST_REQUIRE(orphaned != nullptr);
  BOOST_TEST(std::string(typeNameOf(orphaned)) == "Orphan");

  err.clear();
  BOOST_TEST(catalog.resolveDevice(kVendorB, kSharedProductCode, kSharedRevisionNo, err) == nullptr);
  BOOST_TEST(!err.empty());

  err.clear();
  auto *moduleAtZero = catalog.resolveModule(kVendorZero, kSharedModuleIdent, err);
  BOOST_REQUIRE(moduleAtZero != nullptr);
  BOOST_TEST(std::string(typeNameOf(moduleAtZero)) == "OrphanMod");
  BOOST_TEST(catalog.vendorForModule(kVendorZero, kSharedModuleIdent) == "MissingId");
}

// A module resolves only for the vendor id that its ESI file declares.
BOOST_AUTO_TEST_CASE(ModuleLookupRequiresMatchingVendorId) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "vendor_a.xml", deviceFixture(kVendorA, "VendorA", "DeviceA"));

  EsiCatalog catalog(dir.mPath.string());
  std::string err;

  auto *moduleA = catalog.resolveModule(kVendorA, kSharedModuleIdent, err);
  BOOST_REQUIRE(moduleA != nullptr);
  BOOST_TEST(std::string(typeNameOf(moduleA)) == "DeviceAMod");

  err.clear();
  BOOST_TEST(catalog.resolveModule(kVendorB, kSharedModuleIdent, err) == nullptr);
  BOOST_TEST(!err.empty());
  BOOST_TEST(catalog.vendorForModule(kVendorB, kSharedModuleIdent).empty());
}

BOOST_AUTO_TEST_SUITE_END()
