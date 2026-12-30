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
 *******************************************************************************/

#include "ec_model.h"
#include "forte/util/criticalregion.h"
#include "forte/util/devlog.h"

#include <algorithm>
#include <set>

namespace forte::eclipse4diac::io::ethercat {

  PdoEntry::PdoEntry(uint16_t paPdoIndex, uint16_t paIndex, uint8_t paSubIndex, uint8_t paBitLength) :
      mPdoIndex(paPdoIndex),
      mIndex(paIndex),
      mSubIndex(paSubIndex),
      mBitLength(paBitLength) {
  }

  Pdo::Pdo(uint16_t paIndex, SyncDir paSyncDir, uint8_t paSmIndex) :
      mIndex(paIndex),
      mSyncDir(paSyncDir),
      mSmIndex(paSmIndex) {
  }

  Sync::Sync(uint8_t paIndex, SyncDir paSyncDir) : mIndex(paIndex), mSyncDir(paSyncDir) {
  }

  EntryReg::EntryReg(
      uint16_t paIndex, uint8_t paSubIndex, uint8_t paSyncIndex, unsigned int paPdoPos, unsigned int paEntryPos) :
      mIndex(paIndex),
      mSubIndex(paSubIndex),
      mSyncIndex(paSyncIndex),
      mPdoPos(paPdoPos),
      mEntryPos(paEntryPos),
      mDomainOffset(0),
      mBitPosition(0),
      mOffsetValid(false),
      mHandleOffset(nullptr),
      mHandleBitPosition(nullptr) {
  }

  ECDeviceModel::ECDeviceModel(uint16_t paAlias,
                               uint16_t paPosition,
                               uint32_t paVendorId,
                               uint32_t paProductCode,
                               uint32_t paSlotIndexInc,
                               uint32_t paSlotPdoInc) :
      mAlias(paAlias),
      mPosition(paPosition),
      mVendorId(paVendorId),
      mProductCode(paProductCode),
      mSlotIndexInc(paSlotIndexInc),
      mSlotPdoInc(paSlotPdoInc) {
  }

  ECDeviceModel::~ECDeviceModel() {
    cleanupSync();
  }

  bool ECDeviceModel::addSync(uint8_t paIndex, SyncDir paSyncDir) {
    if (paIndex >= EC_MAX_SYNC_MANAGERS) {
      DEVLOG_WARNING("ethercat[ECDeviceModel]: Device position %u: the ESI declares the invalid sync manager index %u, "
                     "skipping it.\n",
                     static_cast<unsigned int>(mPosition), static_cast<unsigned int>(paIndex));
      return false;
    }
    Sync sync{paIndex, paSyncDir};
    mSyncList.push_back(sync);
    return true;
  }

  bool ECDeviceModel::addPdo(uint16_t paIndex, SyncDir paSyncDir, uint8_t paSmIndex) {
    if (paSmIndex >= EC_MAX_SYNC_MANAGERS) {
      DEVLOG_WARNING("ethercat[ECDeviceModel]: Device position %u: PDO 0x%04x has the invalid sync manager index %u, "
                     "skipping it.\n",
                     static_cast<unsigned int>(mPosition), static_cast<unsigned int>(paIndex),
                     static_cast<unsigned int>(paSmIndex));
      return false;
    }
    Pdo pdo{paIndex, paSyncDir, paSmIndex};
    mPdoList.push_back(pdo);
    return true;
  }

  void ECDeviceModel::addPdoEntry(uint16_t paPdoIndex, uint16_t paIndex, uint8_t paSubIndex, uint8_t paBitlength) {
    PdoEntry entry{paPdoIndex, paIndex, paSubIndex, paBitlength};
    mPdoEntryList.push_back(entry);
  }

  size_t ECDeviceModel::addEntryReg() {
    const PdoEntry &entry = mPdoEntryList.back();
    const Pdo &pdo = mPdoList.back();
    // Count the positions like getSyncs() builds the mapping: the PDOs of the same sync manager in the order they were
    // added, padding entries included.
    unsigned int pdoPos = 0;
    for (const Pdo &other : mPdoList) {
      if (other.mSmIndex == pdo.mSmIndex) {
        ++pdoPos;
      }
    }
    unsigned int entryPos = 0;
    getPdoEntrySize(pdo.mIndex, entryPos);
    mEntryRegList.emplace_back(entry.mIndex, entry.mSubIndex, pdo.mSmIndex, pdoPos - 1, entryPos - 1);
    return mEntryRegList.size() - 1;
  }

  unsigned int ECDeviceModel::syncBitLength(uint8_t paSyncIndex) const {
    unsigned int bitLength = 0;
    for (const PdoEntry &entry : mPdoEntryList) {
      for (const Pdo &pdo : mPdoList) {
        if (pdo.mIndex == entry.mPdoIndex) {
          if (pdo.mSmIndex == paSyncIndex) {
            bitLength += entry.mBitLength;
          }
          break;
        }
      }
    }
    return bitLength;
  }

  bool ECDeviceModel::hasEntryReg(size_t paRegIndex, bool paRequireDomainOffset) {
    util::CCriticalRegion criticalRegion(mMutex);
    return paRegIndex < mEntryRegList.size() && (!paRequireDomainOffset || mEntryRegList[paRegIndex].mOffsetValid);
  }

  bool
  ECDeviceModel::bindHandleOffset(size_t paRegIndex, unsigned int *paHandleOffset, unsigned int *paHandleBitPosition) {
    util::CCriticalRegion criticalRegion(mMutex);
    if (paRegIndex >= mEntryRegList.size() || paHandleOffset == nullptr || paHandleBitPosition == nullptr) {
      return false;
    }
    EntryReg &reg = mEntryRegList[paRegIndex];
    if (reg.mHandleOffset != nullptr && reg.mHandleOffset != paHandleOffset) {
      return false;
    }
    reg.mHandleOffset = paHandleOffset;
    reg.mHandleBitPosition = paHandleBitPosition;
    if (reg.mOffsetValid) {
      *paHandleOffset = reg.mDomainOffset;
      *paHandleBitPosition = reg.mBitPosition;
    }
    return true;
  }

  void ECDeviceModel::unbindHandleOffset(const unsigned int *paHandleOffset) {
    util::CCriticalRegion criticalRegion(mMutex);
    for (EntryReg &reg : mEntryRegList) {
      if (reg.mHandleOffset == paHandleOffset) {
        reg.mHandleOffset = nullptr;
        reg.mHandleBitPosition = nullptr;
      }
    }
  }

  void ECDeviceModel::commitDomainOffsets() {
    util::CCriticalRegion criticalRegion(mMutex);
    for (EntryReg &reg : mEntryRegList) {
      reg.mOffsetValid = true;
      if (reg.mHandleOffset != nullptr) {
        *reg.mHandleOffset = reg.mDomainOffset;
        *reg.mHandleBitPosition = reg.mBitPosition;
      }
    }
  }

  void ECDeviceModel::cleanupSync() {
    if (mCachedSyncs.empty()) {
      return;
    }

    for (auto &sync : mCachedSyncs) {
      if (sync.index != 0xFF) {
        for (unsigned int i = 0; i < sync.n_pdos; i++) {
          delete[] sync.pdos[i].entries;
        }
        delete[] sync.pdos;
      }
    }

    mCachedSyncs.clear();
  }

  void ECDeviceModel::getPdoEntrySize(uint16_t paPdoIndex, unsigned int &paPdoEntrySize) {
    for (int i = 0; i < mPdoEntryList.size(); i++) {
      if (mPdoEntryList[i].mPdoIndex == paPdoIndex) {
        paPdoEntrySize++;
      }
    }
  }

  std::vector<ec_sync_info_t> &ECDeviceModel::getSyncs() {
    // Clean up previously cached syncs if any
    cleanupSync();

    // Sync managers used by the PDOs or declared in the ESI, in ascending order and without duplicates.
    std::set<uint8_t> smIndices;
    for (const Pdo &pdo : mPdoList) {
      smIndices.insert(pdo.mSmIndex);
    }
    for (const Sync &sync : mSyncList) {
      smIndices.insert(sync.mIndex);
    }

    mCachedSyncs.reserve(smIndices.size() + 1);

    for (const uint8_t smIndex : smIndices) {
      // Direction from the ESI <Sm> declaration of this sync manager; without one, from the type of its PDOs.
      const auto esiSync = std::find_if(mSyncList.begin(), mSyncList.end(),
                                        [smIndex](const Sync &paSync) { return paSync.mIndex == smIndex; });
      const bool hasEsiSync = (esiSync != mSyncList.end());
      if (!hasEsiSync && !mSyncList.empty()) {
        DEVLOG_WARNING("ethercat[ECDeviceModel]: Device position %u: SM%u is not an Inputs/Outputs sync manager in the "
                       "ESI, using the direction of its PDOs.\n",
                       static_cast<unsigned int>(mPosition), static_cast<unsigned int>(smIndex));
      }
      // Count the PDOs of this sync manager and check their direction; without an ESI declaration, the last PDO wins.
      unsigned int pdoCount = 0;
      SyncDir dir = hasEsiSync ? esiSync->mSyncDir : SyncDir::In;
      for (const Pdo &pdo : mPdoList) {
        if (pdo.mSmIndex == smIndex) {
          if (hasEsiSync) {
            if (pdo.mSyncDir != dir) {
              DEVLOG_WARNING("ethercat[ECDeviceModel]: Device position %u: PDO 0x%04x does not match the direction of "
                             "SM%u in the ESI, using the ESI direction.\n",
                             static_cast<unsigned int>(mPosition), static_cast<unsigned int>(pdo.mIndex),
                             static_cast<unsigned int>(smIndex));
            }
          } else {
            if ((pdoCount > 0) && (pdo.mSyncDir != dir)) {
              DEVLOG_WARNING("ethercat[ECDeviceModel]: Device position %u: SM%u has input and output PDOs (PDO 0x%04x "
                             "differs), using the direction of the last PDO.\n",
                             static_cast<unsigned int>(mPosition), static_cast<unsigned int>(smIndex),
                             static_cast<unsigned int>(pdo.mIndex));
            }
            dir = pdo.mSyncDir;
          }
          pdoCount++;
        }
      }

      // PDOs of this sync manager with their entries.
      ec_pdo_info_t *pdos = (pdoCount > 0) ? new ec_pdo_info_t[pdoCount] : nullptr;
      int pdoIdx = 0;
      for (const Pdo &pdo : mPdoList) {
        if (pdo.mSmIndex != smIndex) {
          continue;
        }
        unsigned int pdoEntrySize = 0;
        getPdoEntrySize(pdo.mIndex, pdoEntrySize);

        ec_pdo_entry_info_t *entries = new ec_pdo_entry_info_t[pdoEntrySize];
        int entryIdx = 0;
        for (const PdoEntry &entry : mPdoEntryList) {
          if (entry.mPdoIndex == pdo.mIndex) {
            entries[entryIdx] = {entry.mIndex, entry.mSubIndex, entry.mBitLength};
            entryIdx++;
          }
        }
        pdos[pdoIdx] = {pdo.mIndex, pdoEntrySize, entries};
        pdoIdx++;
      }

      mCachedSyncs.emplace_back(smIndex, dir == SyncDir::Out ? EC_DIR_OUTPUT : EC_DIR_INPUT, pdoCount, pdos,
                                EC_WD_DEFAULT);
    }

    // End marker expected by ecrt_slave_config_pdos().
    mCachedSyncs.push_back({.index = 0xff});

    return mCachedSyncs;
  }
} // namespace forte::eclipse4diac::io::ethercat
