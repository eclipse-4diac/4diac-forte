/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Cursor (Composer).
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Moritz Pflaum - unit tests for RevisionNo-keyed ESI devices
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "esi_catalog.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <tinyxml.h>
#include <unistd.h>

using forte::eclipse4diac::io::ethercat::EsiCatalog;

namespace {

  constexpr uint32_t kVendor = 0x2u;
  constexpr uint32_t kProduct = 0x1234u;
  constexpr uint32_t kRevLow = 0x100000u;
  constexpr uint32_t kRevHigh = 0x120000u;

  std::string multiRevisionFixture() {
    return "<?xml version=\"1.0\" ?>\n"
           "<EtherCATInfo>\n"
           "  <Vendor>\n"
           "    <Id>#x2</Id>\n"
           "    <Name>Vendor</Name>\n"
           "  </Vendor>\n"
           "  <Descriptions>\n"
           "    <Devices>\n"
           "      <Device>\n"
           "        <Type ProductCode=\"#x1234\" RevisionNo=\"#x100000\">RevLow</Type>\n"
           "        <Name><![CDATA[RevLow]]></Name>\n"
           "      </Device>\n"
           "      <Device>\n"
           "        <Type ProductCode=\"#x1234\" RevisionNo=\"#x120000\">RevHigh</Type>\n"
           "        <Name><![CDATA[RevHigh]]></Name>\n"
           "      </Device>\n"
           "    </Devices>\n"
           "  </Descriptions>\n"
           "</EtherCATInfo>\n";
  }

  std::string missingRevisionFixture() {
    return "<?xml version=\"1.0\" ?>\n"
           "<EtherCATInfo>\n"
           "  <Vendor>\n"
           "    <Id>#x2</Id>\n"
           "    <Name>Vendor</Name>\n"
           "  </Vendor>\n"
           "  <Descriptions>\n"
           "    <Devices>\n"
           "      <Device>\n"
           "        <Type ProductCode=\"#x1234\">NoRev</Type>\n"
           "        <Name><![CDATA[NoRev]]></Name>\n"
           "      </Device>\n"
           "    </Devices>\n"
           "  </Descriptions>\n"
           "</EtherCATInfo>\n";
  }

  std::string explicitZeroRevisionFixture() {
    return "<?xml version=\"1.0\" ?>\n"
           "<EtherCATInfo>\n"
           "  <Vendor>\n"
           "    <Id>#x2</Id>\n"
           "    <Name>Vendor</Name>\n"
           "  </Vendor>\n"
           "  <Descriptions>\n"
           "    <Devices>\n"
           "      <Device>\n"
           "        <Type ProductCode=\"#x1234\" RevisionNo=\"#x0\">ExplicitZero</Type>\n"
           "        <Name><![CDATA[ExplicitZero]]></Name>\n"
           "      </Device>\n"
           "    </Devices>\n"
           "  </Descriptions>\n"
           "</EtherCATInfo>\n";
  }

  std::string singleRevisionFixture(const char *paRevisionNo, const char *paTypeName) {
    return std::string("<?xml version=\"1.0\" ?>\n"
                       "<EtherCATInfo>\n"
                       "  <Vendor>\n"
                       "    <Id>#x2</Id>\n"
                       "    <Name>Vendor</Name>\n"
                       "  </Vendor>\n"
                       "  <Descriptions>\n"
                       "    <Devices>\n"
                       "      <Device>\n"
                       "        <Type ProductCode=\"#x1234\" RevisionNo=\"") +
           paRevisionNo + "\">" + paTypeName +
           "</Type>\n"
           "      </Device>\n"
           "    </Devices>\n"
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
        mPath = std::filesystem::temp_directory_path() / ("forte_esi_rev_" + std::to_string(::getpid()));
        std::filesystem::remove_all(mPath);
        std::filesystem::create_directories(mPath);
      }

      ~TempDevicesDir() {
        std::error_code ec;
        std::filesystem::remove_all(mPath, ec);
      }
  };

} // namespace

BOOST_AUTO_TEST_SUITE(EtherCAT_EsiCatalog_RevisionKey)

BOOST_AUTO_TEST_CASE(ExactRevisionResolvesCorrectDevice) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "multi.xml", multiRevisionFixture());

  EsiCatalog catalog(dir.mPath.string());
  std::string err;

  auto *low = catalog.resolveDevice(kVendor, kProduct, kRevLow, err);
  BOOST_REQUIRE(low != nullptr);
  BOOST_TEST(std::string(typeNameOf(low)) == "RevLow");

  err.clear();
  auto *high = catalog.resolveDevice(kVendor, kProduct, kRevHigh, err);
  BOOST_REQUIRE(high != nullptr);
  BOOST_TEST(std::string(typeNameOf(high)) == "RevHigh");
}

BOOST_AUTO_TEST_CASE(MissingRevisionFailsWithAvailableList) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "multi.xml", multiRevisionFixture());

  EsiCatalog catalog(dir.mPath.string());
  std::string err;
  auto *missing = catalog.resolveDevice(kVendor, kProduct, 0x999999u, err);
  BOOST_TEST(missing == nullptr);
  BOOST_TEST(err.find("available RevisionNo") != std::string::npos);
  BOOST_TEST(err.find("0x100000") != std::string::npos);
  BOOST_TEST(err.find("0x120000") != std::string::npos);
  BOOST_TEST(err.find("re-import") == std::string::npos);
}

BOOST_AUTO_TEST_CASE(ZeroRevisionMissHintsReimportWhenOthersExist) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "multi.xml", multiRevisionFixture());

  EsiCatalog catalog(dir.mPath.string());
  std::string err;
  auto *missing = catalog.resolveDevice(kVendor, kProduct, 0u, err);
  BOOST_TEST(missing == nullptr);
  BOOST_TEST(err.find("available RevisionNo") != std::string::npos);
  BOOST_TEST(err.find("re-import device types") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(MissingRevisionAttributeKeysAsZero) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "norev.xml", missingRevisionFixture());

  EsiCatalog catalog(dir.mPath.string());
  std::string err;
  auto *device = catalog.resolveDevice(kVendor, kProduct, 0u, err);
  BOOST_REQUIRE(device != nullptr);
  BOOST_TEST(std::string(typeNameOf(device)) == "NoRev");
}

// A second file with one of the revisions blocks only that revision.
// Absent RevisionNo and explicit RevisionNo="#x0" are the same key.
BOOST_AUTO_TEST_CASE(MissingAttributeAndExplicitZeroShareKey) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "a_missing.xml", missingRevisionFixture());
  writeFile(dir.mPath / "b_zero.xml", explicitZeroRevisionFixture());

  EsiCatalog catalog(dir.mPath.string());
  BOOST_TEST(catalog.deviceDuplicateCount() == 1u);

  std::string err;
  BOOST_TEST(catalog.resolveDevice(kVendor, kProduct, 0u, err) == nullptr);
  BOOST_TEST(err.find("blocked") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(DuplicateRevisionBlocksOnlyThatRevision) {
  TempDevicesDir dir;
  writeFile(dir.mPath / "a_multi.xml", multiRevisionFixture());
  writeFile(dir.mPath / "b_low.xml", singleRevisionFixture("#x100000", "OtherLow"));

  EsiCatalog catalog(dir.mPath.string());
  BOOST_TEST(catalog.deviceDuplicateCount() == 1u);

  std::string err;
  BOOST_TEST(catalog.resolveDevice(kVendor, kProduct, kRevLow, err) == nullptr);
  BOOST_TEST(err.find("blocked") != std::string::npos);
  BOOST_TEST(err.find("a_multi.xml") != std::string::npos);
  BOOST_TEST(err.find("b_low.xml") != std::string::npos);

  err.clear();
  auto *high = catalog.resolveDevice(kVendor, kProduct, kRevHigh, err);
  BOOST_REQUIRE(high != nullptr);
  BOOST_TEST(std::string(typeNameOf(high)) == "RevHigh");
}

BOOST_AUTO_TEST_SUITE_END()
