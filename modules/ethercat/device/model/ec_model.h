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
 *   Tim Grocki - delete copy constructor and copy assignment
 *******************************************************************************/

#pragma once

#include <cstdint>
#include <vector>
#include "ecrt.h"
#include "forte/arch/forte_sync.h"

namespace forte::eclipse4diac::io::ethercat {

  typedef enum { In, Out } SyncDir;

  struct PdoEntry {
      uint16_t mPdoIndex;
      uint16_t mIndex;
      uint8_t mSubIndex;
      uint8_t mBitLength;

      PdoEntry() = default;
      PdoEntry(uint16_t paPdoIndex, uint16_t paIndex, uint8_t paSubIndex, uint8_t paBitLength);
  };

  struct Pdo {
      uint16_t mIndex;
      SyncDir mSyncDir;
      uint8_t mSmIndex;

      Pdo() = default;
      Pdo(uint16_t paIndex, SyncDir paDir, uint8_t paSmIndex);
  };

  struct Sync {
      uint8_t mIndex;
      SyncDir mSyncDir;

      Sync() = default;
      Sync(uint8_t paIndex, SyncDir paDir);
  };

  /** A PDO entry is registered by its position in the mapping, because entry indices need not be unique. */
  struct EntryReg {
      uint16_t mIndex;
      uint8_t mSubIndex;
      uint8_t mSyncIndex;
      unsigned int mPdoPos;
      unsigned int mEntryPos;
      unsigned int mDomainOffset;
      unsigned int mBitPosition;
      bool mOffsetValid;
      unsigned int *mHandleOffset;
      unsigned int *mHandleBitPosition;

      EntryReg(
          uint16_t paIndex, uint8_t paSubIndex, uint8_t paSyncIndex, unsigned int paPdoPos, unsigned int paEntryPos);
  };

  struct ECDeviceModel {
      uint16_t mAlias;
      uint16_t mPosition;
      uint32_t mVendorId;
      uint32_t mProductCode;

      uint32_t mSlotIndexInc = 0;
      uint32_t mSlotPdoInc = 0;

      std::vector<Sync> mSyncList;
      std::vector<Pdo> mPdoList;
      std::vector<PdoEntry> mPdoEntryList;
      std::vector<EntryReg> mEntryRegList;

      /** Guards the lists and the handle bindings, which are used by both the FB thread and the bus thread. */
      arch::CSyncObject mMutex;
      /** Set when the bus hands the model to the EtherCAT master; the lists must not grow afterwards. */
      bool mFrozen = false;

      ECDeviceModel() = default;
      ECDeviceModel(uint16_t paAlias,
                    uint16_t paPosition,
                    uint32_t paVendorId,
                    uint32_t paProductCode,
                    uint32_t paSlotIndexInc,
                    uint32_t paSlotPdoInc);
      ~ECDeviceModel();

      ECDeviceModel(const ECDeviceModel &) = delete;
      ECDeviceModel &operator=(const ECDeviceModel &) = delete;

      // The caller must hold mMutex for the following functions.
      /** Declares the sync manager paSyncIndex as Inputs/Outputs. Returns false and adds nothing if paSyncIndex is not
       *  below EC_MAX_SYNC_MANAGERS.
       */
      bool addSync(uint8_t paSyncIndex, SyncDir paDir);
      /** Adds a PDO on the sync manager paSmIndex. Returns false and adds nothing if paSmIndex is not below
       *  EC_MAX_SYNC_MANAGERS; the entries of such a PDO must not be added either.
       */
      bool addPdo(uint16_t paPdoIndex, SyncDir paDir, uint8_t paSmIndex);
      void addPdoEntry(uint16_t paPdoIndex, uint16_t paEntryIndex, uint8_t paSubIndex, uint8_t paBitLength);
      /** Registers the last added PDO entry and returns its index in mEntryRegList. */
      size_t addEntryReg();
      /** Returns the bit length of the PDO entries added so far on the sync manager paSyncIndex. */
      unsigned int syncBitLength(uint8_t paSyncIndex) const;
      /** Builds the sync manager configuration of the device for ecrt_slave_config_pdos(): one entry per sync manager
       *  that is used by the PDOs or declared as Inputs/Outputs in the ESI (mSyncList), in ascending order, each with
       *  its PDOs and their entries, followed by the end marker (index 0xff). A declared sync manager without PDOs gets
       *  an entry without PDOs, so that the master clears its PDO assignment. The direction of a sync manager is taken
       *  from its ESI <Sm> declaration, for a sync manager without one from the type of its PDOs.
       *  The returned array is owned by the model and stays valid until the next call, cleanupSync() or the destruction
       *  of the model.
       */
      std::vector<ec_sync_info_t> &getSyncs();

      // The following functions lock mMutex themselves.
      bool hasEntryReg(size_t paRegIndex, bool paRequireDomainOffset);
      /** Binds the domain byte offset and bit position of a handle to the entry. Fails if the entry is not registered
       *  or already bound to another handle. */
      bool bindHandleOffset(size_t paRegIndex, unsigned int *paHandleOffset, unsigned int *paHandleBitPosition);
      void unbindHandleOffset(const unsigned int *paHandleOffset);
      void commitDomainOffsets();

      /** Frees the array returned by getSyncs(), including its PDO and entry arrays. Does nothing if there is none. */
      void cleanupSync();

      void getPdoEntrySize(uint16_t paPdoIndex, unsigned int &paPdoEntrySize);

    private:
      std::vector<ec_sync_info_t> mCachedSyncs;
  };
} // namespace forte::eclipse4diac::io::ethercat
