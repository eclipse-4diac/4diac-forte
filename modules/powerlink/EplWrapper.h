/*******************************************************************************
 * Copyright (c) 2012 AIT, ACIN, fortiss GmbH, HR Agrartechnik GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Filip Andren, Alois Zoitl - initial API and implementation and/or initial documentation
 *   Franz Höpfinger - migration to openPOWERLINK V2
 *******************************************************************************/
#ifndef _EPLWRAPPER_H_
#define _EPLWRAPPER_H_

#include "ProcessImageMatrix.h"
#include "EplCNCallback.h"
#include "forte/util/singlet.h"
#include <vector>
#include "forte/arch/forte_sync.h"

#include <atomic>
#include <cstddef>
#include <string>

namespace forte::powerlink {

struct EplMapping {
    struct EplMappingValues {
        unsigned int mDataSize;
        unsigned int mPiOffset;
        unsigned int mBitOffset;
        char *mCurrentValue;

        EplMappingValues(unsigned int paDataSize, unsigned int paPiOffset, unsigned int paBitOffset) :
            mDataSize(paDataSize),
            mPiOffset(paPiOffset),
            mBitOffset(paBitOffset) {
          mCurrentValue = new char[paDataSize];
          for (unsigned int i = 0; i < paDataSize; i++) {
            mCurrentValue[i] = 0x00;
          }
        }

        ~EplMappingValues() {
          delete[] mCurrentValue;
        }

      private:
        EplMappingValues(const EplMappingValues &paObj);

        EplMappingValues &operator=(const EplMappingValues &paObj);
    };

    typedef std::vector<EplMappingValues *> TEplMappingList;
    TEplMappingList mCurrentValues;

    ~EplMapping() {
      clear();
    }

    void clear() {
      for (EplMappingValues *value : mCurrentValues) {
        delete value;
      }
      mCurrentValues.clear();
    }
};

// CEplStackWrapper implemented as class
// cppcheck-suppress noConstructor
class CEplStackWrapper {
    DECLARE_SINGLETON(CEplStackWrapper)

  public:
    /*! \brief Blocking of real-time signals
     *
     *  This must be called in main.cpp before the event execution thread is started
     */
    static void eplMainInit();

    int eplStackInit(const char *paXmlFile, const char *paCdcFile, const char *paEthDeviceName);

    int eplStackShutdown();

    CProcessImageMatrix *getProcessImageMatrixIn();

    CProcessImageMatrix *getProcessImageMatrixOut();

    char *getProcImageIn();

    char *getProcImageOut();

    void waitUntilOperational(bool paWait);

    void registerCallback(IEplCNCallback *paCallback);

    void executeAllCallbacks();

    //! Called by the stack on NMT state changes of the managed nodes
    void setOperational() {
      mOperational = true;
    }

  private:
    /*! \brief Select the network interface given by the user
     *
     * paEthDeviceName may be a MAC address (e.g., 00-11-22-33-44-55 or 00:11:22:33:44:55),
     * an interface name (e.g., eth0) or a part of the interface description.
     *
     * \return true if an interface was found, the system name is stored in paDevName
     */
    static bool selectNetworkInterface(const char *paEthDeviceName, char *paDevName, size_t paDevNameSize);

    int eplStackShutdownUnlocked();

    void releaseResources();

    CProcessImageMatrix mProcMatrixIn;
    CProcessImageMatrix mProcMatrixOut;

    char *mAppProcessImageIn{nullptr};
    char *mAppProcessImageOut{nullptr};

    bool mInitWait{false};
    std::atomic<bool> mOperational{false};
    bool mStackCreated{false};

    std::vector<IEplCNCallback *> mCallbackList;

    //! the stack keeps a pointer to the CDC file name, so the wrapper owns the string
    std::string mCdcFilename;

    arch::CSyncObject mSync;
    //! serializes stack start up and shut down
    arch::CSyncObject mInitSync;
};

} // namespace forte::powerlink

#endif
