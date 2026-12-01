/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - initial API and implementation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "../../../modules/ethercat/device/model/ec_model.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    void checkSync(const ec_sync_info_t &paSync, uint8_t paIndex, ec_direction_t paDir, unsigned int paPdoCount) {
      BOOST_TEST(paSync.index == paIndex);
      BOOST_TEST((paSync.dir == paDir));
      BOOST_TEST(paSync.n_pdos == paPdoCount);
      BOOST_TEST((paSync.watchdog_mode == EC_WD_DEFAULT));
    }
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECDeviceModel_Tests)

  BOOST_AUTO_TEST_CASE(inputsOnSm0) {
    // EL1008: no mailbox, TxPdos on SM0
    ECDeviceModel model(0, 1, 0x2, 0x3f03052, 0, 0);
    model.addSync(0, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);
    model.addPdo(0x1a01, SyncDir::In, 0);
    model.addPdoEntry(0x1a01, 0x6010, 1, 1);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_INPUT, 2);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1a00);
    BOOST_TEST(syncs[0].pdos[0].n_entries == 1);
    BOOST_TEST(syncs[0].pdos[0].entries[0].index == 0x6000);
    BOOST_TEST(syncs[0].pdos[0].entries[0].subindex == 1);
    BOOST_TEST(syncs[0].pdos[0].entries[0].bit_length == 1);
    BOOST_TEST(syncs[0].pdos[1].index == 0x1a01);
    BOOST_TEST(syncs[0].pdos[1].entries[0].index == 0x6010);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(outputsOnSm0) {
    // EL2008: no mailbox, RxPdos on SM0
    ECDeviceModel model(0, 2, 0x2, 0x7d83052, 0, 0);
    model.addSync(0, SyncDir::Out);
    model.addPdo(0x1600, SyncDir::Out, 0);
    model.addPdoEntry(0x1600, 0x7000, 1, 1);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_OUTPUT, 1);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1600);
    BOOST_TEST(syncs[0].pdos[0].entries[0].index == 0x7000);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(mailboxDeviceUsesSm2AndSm3InAscendingOrder) {
    ECDeviceModel model(0, 3, 0x2, 0x1, 0, 0);
    model.addSync(2, SyncDir::Out);
    model.addSync(3, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 3);
    model.addPdoEntry(0x1a00, 0x6000, 1, 16);
    model.addPdo(0x1600, SyncDir::Out, 2);
    model.addPdoEntry(0x1600, 0x7000, 1, 16);
    model.addPdoEntry(0x1600, 0x7000, 2, 16);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 2, EC_DIR_OUTPUT, 1);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1600);
    BOOST_TEST(syncs[0].pdos[0].n_entries == 2);
    BOOST_TEST(syncs[0].pdos[0].entries[1].subindex == 2);
    checkSync(syncs[1], 3, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].pdos[0].index == 0x1a00);
    BOOST_TEST(syncs[2].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(twoSyncManagersWithTheSameDirection) {
    // e.g. EL1202-0100: inputs on SM0 and SM1
    ECDeviceModel model(0, 5, 0x2, 0x1, 0, 0);
    model.addSync(0, SyncDir::In);
    model.addSync(1, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);
    model.addPdo(0x1a01, SyncDir::In, 1);
    model.addPdoEntry(0x1a01, 0x6010, 1, 32);
    model.addPdo(0x1a02, SyncDir::In, 0);
    model.addPdoEntry(0x1a02, 0x6020, 1, 1);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_INPUT, 2);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1a00);
    BOOST_TEST(syncs[0].pdos[1].index == 0x1a02);
    checkSync(syncs[1], 1, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].pdos[0].index == 0x1a01);
    BOOST_TEST(syncs[1].pdos[0].entries[0].bit_length == 32);
    BOOST_TEST(syncs[2].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(outputsAndInputsWithoutMailbox) {
    // e.g. EL1852: outputs on SM0, inputs on SM1
    ECDeviceModel model(0, 6, 0x2, 0x1, 0, 0);
    model.addSync(0, SyncDir::Out);
    model.addSync(1, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 1);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);
    model.addPdo(0x1600, SyncDir::Out, 0);
    model.addPdoEntry(0x1600, 0x7000, 1, 1);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_OUTPUT, 1);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1600);
    checkSync(syncs[1], 1, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].pdos[0].index == 0x1a00);
    BOOST_TEST(syncs[2].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(manySyncManagersInAscendingOrder) {
    // e.g. EL1262-0010: process data on SM2, SM3, SM4, SM5 and SM7
    ECDeviceModel model(0, 7, 0x2, 0x1, 0, 0);
    model.addSync(2, SyncDir::Out);
    model.addSync(3, SyncDir::In);
    model.addSync(4, SyncDir::Out);
    model.addSync(5, SyncDir::In);
    model.addSync(7, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 3);
    model.addPdoEntry(0x1a00, 0x6000, 1, 8);
    model.addPdo(0x1a01, SyncDir::In, 5);
    model.addPdoEntry(0x1a01, 0x6010, 1, 8);
    model.addPdo(0x1a02, SyncDir::In, 7);
    model.addPdoEntry(0x1a02, 0x6020, 1, 8);
    model.addPdo(0x1600, SyncDir::Out, 2);
    model.addPdoEntry(0x1600, 0x7000, 1, 8);
    model.addPdo(0x1601, SyncDir::Out, 4);
    model.addPdoEntry(0x1601, 0x7010, 1, 8);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 2, EC_DIR_OUTPUT, 1);
    checkSync(syncs[1], 3, EC_DIR_INPUT, 1);
    checkSync(syncs[2], 4, EC_DIR_OUTPUT, 1);
    checkSync(syncs[3], 5, EC_DIR_INPUT, 1);
    checkSync(syncs[4], 7, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[4].pdos[0].index == 0x1a02);
    BOOST_TEST(syncs[5].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(invalidSyncManagerIndexIsRejected) {
    // 255 would otherwise end the list early, 16 does not exist
    ECDeviceModel model(0, 9, 0x2, 0x1, 0, 0);
    BOOST_TEST(!model.addPdo(0x1a00, SyncDir::In, 255));
    BOOST_TEST(!model.addPdo(0x1a01, SyncDir::In, 16));
    BOOST_TEST(!model.addSync(16, SyncDir::In));
    BOOST_TEST(model.addPdo(0x1a02, SyncDir::In, 3));
    model.addPdoEntry(0x1a02, 0x6020, 1, 8);
    const size_t reg = model.addEntryReg();

    BOOST_TEST(model.mEntryRegList[reg].mSyncIndex == 3);
    BOOST_TEST(model.mEntryRegList[reg].mPdoPos == 0U);
    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 3, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[0].pdos[0].index == 0x1a02);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(deviceWithoutPdos) {
    // EK1100: no process data
    ECDeviceModel model(0, 0, 0x2, 0x44c2c52, 0, 0);

    const ec_sync_info_t *syncs = model.getSyncs();
    BOOST_TEST(syncs[0].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(mixedDirectionsUseLastPdo) {
    // invalid ESI: one sync manager, not declared as Inputs/Outputs, with input and output PDOs
    ECDeviceModel model(0, 4, 0x2, 0x1, 0, 0);
    model.addPdo(0x1600, SyncDir::Out, 2);
    model.addPdoEntry(0x1600, 0x7000, 1, 8);
    model.addPdo(0x1a00, SyncDir::In, 2);
    model.addPdoEntry(0x1a00, 0x6000, 1, 8);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 2, EC_DIR_INPUT, 2);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(repeatedCallReplacesCachedSyncs) {
    ECDeviceModel model(0, 1, 0x2, 0x3f03052, 0, 0);
    model.addSync(0, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);

    model.getSyncs();
    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(entryRegistrationPositionsPerSyncManager) {
    // positions for ecrt_slave_config_reg_pdo_entry_pos(): PDO position and entry position inside each sync manager
    ECDeviceModel model(0, 11, 0x2, 0x1, 0, 0);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 8);
    const size_t a1 = model.addEntryReg();
    model.addPdoEntry(0x1a00, 0x6000, 2, 8);
    const size_t a2 = model.addEntryReg();
    model.addPdo(0x1a01, SyncDir::In, 1);
    model.addPdoEntry(0x1a01, 0x6010, 1, 16);
    const size_t b1 = model.addEntryReg();
    model.addPdo(0x1a02, SyncDir::In, 0);
    model.addPdoEntry(0x1a02, 0x6020, 1, 8);
    const size_t c1 = model.addEntryReg();

    BOOST_TEST(model.mEntryRegList[a1].mSyncIndex == 0);
    BOOST_TEST(model.mEntryRegList[a1].mPdoPos == 0U);
    BOOST_TEST(model.mEntryRegList[a1].mEntryPos == 0U);
    BOOST_TEST(model.mEntryRegList[a2].mEntryPos == 1U);
    BOOST_TEST(model.mEntryRegList[b1].mSyncIndex == 1);
    BOOST_TEST(model.mEntryRegList[b1].mPdoPos == 0U);
    BOOST_TEST(model.mEntryRegList[c1].mSyncIndex == 0);
    BOOST_TEST(model.mEntryRegList[c1].mPdoPos == 1U);
    BOOST_TEST(model.mEntryRegList[c1].mEntryPos == 0U);

    // the same order as getSyncs() builds the mapping
    const ec_sync_info_t *syncs = model.getSyncs();
    BOOST_TEST(syncs[0].pdos[1].index == 0x1a02);
    BOOST_TEST(syncs[1].pdos[0].index == 0x1a01);
  }

  BOOST_AUTO_TEST_CASE(syncBitLengthPerSyncManager) {
    ECDeviceModel model(0, 12, 0x2, 0x1, 0, 0);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);
    model.addPdo(0x1a01, SyncDir::In, 1);
    model.addPdoEntry(0x1a01, 0x6010, 1, 16);
    model.addPdo(0x1a02, SyncDir::In, 0);
    model.addPdoEntry(0x1a02, 0x6020, 1, 8);

    BOOST_TEST(model.syncBitLength(0) == 9U);
    BOOST_TEST(model.syncBitLength(1) == 16U);
    BOOST_TEST(model.syncBitLength(2) == 0U);
  }

  BOOST_AUTO_TEST_CASE(pdoTypeNotMatchingEsiSyncUsesEsiDirection) {
    ECDeviceModel model(0, 1, 0x2, 0x1, 0, 0);
    model.addSync(0, SyncDir::In);
    model.addPdo(0x1600, SyncDir::Out, 0);
    model.addPdoEntry(0x1600, 0x7000, 1, 8);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(withoutEsiSyncDeclarationsDirectionFromPdoType) {
    // e.g. an ESI exported from the SII: <Sm> elements without Inputs/Outputs text
    ECDeviceModel model(0, 8, 0x2, 0x1, 0, 0);
    model.addPdo(0x1a00, SyncDir::In, 3);
    model.addPdoEntry(0x1a00, 0x6000, 1, 8);
    model.addPdo(0x1600, SyncDir::Out, 0);
    model.addPdoEntry(0x1600, 0x7000, 1, 8);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 0, EC_DIR_OUTPUT, 1);
    checkSync(syncs[1], 3, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[2].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(declaredSyncManagerWithoutPdosIsConfiguredEmpty) {
    // e.g. an input terminal with mailbox: SM2 declared as Outputs, but no RxPdo assigned to it
    ECDeviceModel model(0, 10, 0x2, 0x1, 0, 0);
    model.addSync(2, SyncDir::Out);
    model.addSync(3, SyncDir::In);
    model.addPdo(0x1a00, SyncDir::In, 3);
    model.addPdoEntry(0x1a00, 0x6000, 1, 16);

    const ec_sync_info_t *syncs = model.getSyncs();
    checkSync(syncs[0], 2, EC_DIR_OUTPUT, 0);
    BOOST_TEST(syncs[0].pdos == nullptr);
    checkSync(syncs[1], 3, EC_DIR_INPUT, 1);
    BOOST_TEST(syncs[1].pdos[0].index == 0x1a00);
    BOOST_TEST(syncs[2].index == 0xff);
  }

  BOOST_AUTO_TEST_CASE(boundHandleGetsDomainOffsetAndBitPosition) {
    ECDeviceModel model(0, 1, 0x2, 0x3f03052, 0, 0);
    model.addPdo(0x1a00, SyncDir::In, 0);
    model.addPdoEntry(0x1a00, 0x6000, 1, 1);
    const size_t early = model.addEntryReg();
    model.addPdo(0x1a01, SyncDir::In, 0);
    model.addPdoEntry(0x1a01, 0x6010, 1, 1);
    const size_t late = model.addEntryReg();

    unsigned int earlyOffset = 99;
    unsigned int earlyBit = 99;
    BOOST_TEST(model.bindHandleOffset(early, &earlyOffset, &earlyBit));
    BOOST_TEST(earlyOffset == 99U);
    BOOST_TEST(earlyBit == 99U);

    model.mEntryRegList[early].mDomainOffset = 4;
    model.mEntryRegList[early].mBitPosition = 0;
    model.mEntryRegList[late].mDomainOffset = 4;
    model.mEntryRegList[late].mBitPosition = 1;
    model.commitDomainOffsets();
    BOOST_TEST(earlyOffset == 4U);
    BOOST_TEST(earlyBit == 0U);

    unsigned int lateOffset = 0;
    unsigned int lateBit = 0;
    BOOST_TEST(model.bindHandleOffset(late, &lateOffset, &lateBit));
    BOOST_TEST(lateOffset == 4U);
    BOOST_TEST(lateBit == 1U);

    unsigned int otherOffset = 0;
    unsigned int otherBit = 0;
    BOOST_TEST(!model.bindHandleOffset(late, &otherOffset, &otherBit));
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
