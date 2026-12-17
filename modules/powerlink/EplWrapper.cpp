/*******************************************************************************
 * Copyright (c) 2012 AIT, ACIN, fortiss GmbH, HR Agrartechnik GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Filip Andren, Alois Zoitl, Ewald Weinhandl - initial API and implementation and/or initial documentation
 *   Michael Gafert - renamed variables to match powerlink library
 *   Franz Höpfinger - migration to openPOWERLINK V2
 *******************************************************************************/
#include "EplWrapper.h"
#include "ProcessImageMatrix.h"
#include "EplXmlReader.h"
#include "forte/arch/forte_thread.h"
#include "forte/util/criticalregion.h"
#include "forte/util/devlog.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_ // prevent windows.h from including winsock.h
#endif
#include <windows.h>
#else
#include <csignal>
#include <pthread.h>
#endif

// openPOWERLINK headers last, they define a lot of generic macros (BYTE, TRUE, ...)
#include <oplk/oplk.h>
#include <oplk/debugstr.h>
#include <obdcreate/obdcreate.h>
#include <obdpi.h>

namespace forte::powerlink {

namespace {
  constexpr UINT8 cNodeId = C_ADR_MN_DEF_NODE_ID; // 0xF0 => MN
  constexpr UINT32 cIpAddress = 0xc0a86401; // 192.168.100.1
  constexpr UINT32 cSubnetMask = 0xFFFFFF00; // 255.255.255.0
  constexpr const char *cHostname = "4diac FORTE MN";
  constexpr UINT32 cCycleLen = 10000; // [us], the real value is taken from the CDC

  tOplkError appCbEvent(tOplkApiEventType paEventType, const tOplkApiEventArg *paEventArg, void *paUserArg);
  tOplkError appCbSync();

  //! Normalize a MAC address string to 12 upper case hex digits, returns false if it is no MAC address
  bool normalizeMac(const char *paMac, char (&paResult)[13]) {
    size_t digits = 0;
    for (const char *c = paMac; *c != '\0'; ++c) {
      if (std::isxdigit(static_cast<unsigned char>(*c))) {
        if (digits >= 12) {
          return false;
        }
        paResult[digits++] = static_cast<char>(std::toupper(static_cast<unsigned char>(*c)));
      } else if (*c != '-' && *c != ':') {
        return false;
      }
    }
    paResult[digits] = '\0';
    return digits == 12;
  }
} // namespace

namespace {
#ifdef _WIN32
  /*! \brief Load the pcap library used by the Ethernet driver of the stack
   *
   * wpcap.dll is delay-loaded, so a missing Npcap/WinPcap installation must be detected before the stack
   * calls into it. Npcap installs the library into System32\\Npcap if the WinPcap compatibility mode is off.
   */
  bool loadPcapLibrary() {
    if (LoadLibraryA("wpcap.dll") != nullptr) {
      return true;
    }
    char npcapDir[MAX_PATH];
    const UINT len = GetSystemDirectoryA(npcapDir, MAX_PATH);
    if (len == 0 || len + sizeof("\\Npcap") > MAX_PATH) {
      return false;
    }
    std::strcat(npcapDir, "\\Npcap");
    return SetDllDirectoryA(npcapDir) && LoadLibraryA("wpcap.dll") != nullptr;
  }
#endif
} // namespace

DEFINE_SINGLETON(CEplStackWrapper);

void CEplStackWrapper::eplMainInit() {
#ifndef _WIN32
  /*
   * We have to block the real time signals used by the timer modules of the stack so
   * that they are able to wait on them using sigwaitinfo! This has to happen before any
   * other thread is created so that all threads inherit the signal mask.
   */
  sigset_t mask;
  sigemptyset(&mask);
  sigaddset(&mask, SIGRTMIN);
  sigaddset(&mask, SIGRTMIN + 1);
  pthread_sigmask(SIG_BLOCK, &mask, nullptr);
#endif
}

CEplStackWrapper::CEplStackWrapper() = default;

CEplStackWrapper::~CEplStackWrapper() = default;

int CEplStackWrapper::eplStackInit(const char *paXmlFile, const char *paCdcFile, const char *paEthDeviceName) {
  util::CCriticalRegion criticalRegion(mInitSync);
  if (mStackCreated) {
    DEVLOG_ERROR("[powerlink] Stack is already running\n");
    return kErrorApiInvalidParam;
  }

  DEVLOG_INFO("[powerlink] Using openPOWERLINK stack %s\n", oplk_getVersionString());

#ifdef _WIN32
  if (!loadPcapLibrary()) {
    DEVLOG_ERROR("[powerlink] wpcap.dll not found, please install Npcap or WinPcap\n");
    return kErrorNoResource;
  }
#endif

  // Read and process XML file, a previous failed attempt may have left entries behind
  releaseResources();
  CEplXmlReader xmlReader(&mProcMatrixIn, &mProcMatrixOut);
  xmlReader.readXmlFile(paXmlFile);

  const size_t procInSize = mProcMatrixIn.getProcessImageSize();
  const size_t procOutSize = mProcMatrixOut.getProcessImageSize();
  if (!mProcMatrixIn.fitsInto(procInSize) || !mProcMatrixOut.fitsInto(procOutSize)) {
    DEVLOG_ERROR("[powerlink] %s contains channels outside of the process image\n", paXmlFile);
    releaseResources();
    return kErrorApiPISizeExceeded;
  }

  tOplkError ret = oplk_initialize();
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_initialize() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
    releaseResources();
    return ret;
  }

  static char devName[OPLK_MAX_ETH_DEVICE_NAME];
  if (!selectNetworkInterface(paEthDeviceName, devName, sizeof(devName))) {
    DEVLOG_ERROR("[powerlink] Invalid MAC address or device name '%s' specified\n", paEthDeviceName);
    oplk_exit();
    releaseResources();
    return kErrorNoResource;
  }

  static tOplkApiInitParam initParam;
  std::memset(&initParam, 0, sizeof(initParam));
  initParam.sizeOfInitParam = sizeof(initParam);
  initParam.hwParam.pDevName = devName;

  initParam.nodeId = cNodeId;
  initParam.ipAddress = (0xFFFFFF00 & cIpAddress) | initParam.nodeId;
  // MAC address 00:00:00:00:00:00 => the driver uses the real hardware address
  std::memset(initParam.aMacAddress, 0, sizeof(initParam.aMacAddress));

  initParam.fAsyncOnly = FALSE;
  initParam.featureFlags = 0xFFFFFFFFU;
  initParam.cycleLen = cCycleLen; // required for error detection
  initParam.isochrTxMaxPayload = 256; // const
  initParam.isochrRxMaxPayload = 1490; // const
  initParam.presMaxLatency = 50000; // const; only required for IdentRes
  initParam.preqActPayloadLimit = 36; // required for initialisation (+28 bytes)
  initParam.presActPayloadLimit = 36; // required for initialisation of Pres frame (+28 bytes)
  initParam.asndMaxLatency = 150000; // const; only required for IdentRes
  initParam.multiplCylceCnt = 0; // required for error detection
  initParam.asyncMtu = 1500; // required to set up max frame size
  initParam.prescaler = 2; // required for sync
  initParam.lossOfFrameTolerance = 500000;
  initParam.asyncSlotTimeout = 3000000;
  initParam.waitSocPreq = 150000; // as used with openPOWERLINK V1
  initParam.deviceType = 0xFFFFFFFFU; // NMT_DeviceType_U32
  initParam.vendorId = 0xFFFFFFFFU; // NMT_IdentityObject_REC.VendorId_U32
  initParam.productCode = 0xFFFFFFFFU; // NMT_IdentityObject_REC.ProductCode_U32
  initParam.revisionNumber = 0xFFFFFFFFU; // NMT_IdentityObject_REC.RevisionNo_U32
  initParam.serialNumber = 0xFFFFFFFFU; // NMT_IdentityObject_REC.SerialNo_U32

  initParam.subnetMask = cSubnetMask;
  initParam.defaultGateway = 0;
  std::strncpy(reinterpret_cast<char *>(initParam.sHostname), cHostname, sizeof(initParam.sHostname) - 1);
  initParam.syncNodeId = C_ADR_SYNC_ON_SOA;
  initParam.fSyncOnPrcNode = FALSE;

  // the complete stack is linked into FORTE, therefore the stack calls the sync callback directly
  initParam.pfnCbEvent = appCbEvent;
  initParam.pfnCbSync = appCbSync;

  ret = obdcreate_initObd(&initParam.obdInitParam);
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] obdcreate_initObd() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
    oplk_exit();
    releaseResources();
    return ret;
  }

  DEVLOG_INFO("[powerlink] Starting Managing Node on %s\n", devName);

  ret = oplk_create(&initParam);
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_create() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
#ifndef _WIN32
    if (ret == kErrorNoResource) {
      DEVLOG_ERROR("[powerlink] FORTE needs root or the capabilities cap_net_raw, cap_net_admin and cap_sys_nice\n");
    }
#endif
    oplk_exit();
    releaseResources();
    return ret;
  }
  mStackCreated = true;

  mCdcFilename = (paCdcFile != nullptr) ? paCdcFile : "";
  ret = oplk_setCdcFilename(mCdcFilename.c_str());
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_setCdcFilename(%s) failed: %s (0x%04X)\n", mCdcFilename.c_str(),
                 debugstr_getRetValStr(ret), ret);
    eplStackShutdownUnlocked();
    return ret;
  }

  ret = oplk_allocProcessImage(procInSize, procOutSize);
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_allocProcessImage() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
    eplStackShutdownUnlocked();
    return ret;
  }
  mAppProcessImageIn = static_cast<char *>(oplk_getProcessImageIn());
  mAppProcessImageOut = static_cast<char *>(oplk_getProcessImageOut());

  // link the CiA 302-4 process image objects (0xA000 ff.) to the process image
  if (UINT errorIndex = obdpi_setupProcessImage(); errorIndex != 0) {
    DEVLOG_ERROR("[powerlink] Setting up the process image failed at index 0x%04X\n", errorIndex);
    eplStackShutdownUnlocked();
    return kErrorApiPINotAllocated;
  }

  mOperational = false;

  // start processing
  ret = oplk_execNmtCommand(kNmtEventSwReset);
  if (ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_execNmtCommand() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
    eplStackShutdownUnlocked();
    return ret;
  }

  if (mInitWait) {
    while (!mOperational) {
      arch::CThread::sleepThread(1);
    }
  }

  return ret;
}

int CEplStackWrapper::eplStackShutdown() {
  util::CCriticalRegion criticalRegion(mInitSync);
  return eplStackShutdownUnlocked();
}

int CEplStackWrapper::eplStackShutdownUnlocked() {
  tOplkError ret = kErrorOk;
  if (mStackCreated) {
    // halt the NMT state machine so the processing of POWERLINK frames stops
    oplk_execNmtCommand(kNmtEventSwitchOff);
    oplk_freeProcessImage();
    ret = oplk_destroy();
    DEVLOG_INFO("[powerlink] oplk_destroy(): %s (0x%04X)\n", debugstr_getRetValStr(ret), ret);
    oplk_exit();
    mStackCreated = false;
    mCdcFilename.clear();
  }
  releaseResources();
  return ret;
}

void CEplStackWrapper::releaseResources() {
  mProcMatrixIn.clearAll();
  mProcMatrixOut.clearAll();
  mSync.lock();
  mCallbackList.clear();
  mSync.unlock();
  // the process images are owned by the stack
  mAppProcessImageIn = nullptr;
  mAppProcessImageOut = nullptr;
}

CProcessImageMatrix *CEplStackWrapper::getProcessImageMatrixIn() {
  return &mProcMatrixIn;
}

CProcessImageMatrix *CEplStackWrapper::getProcessImageMatrixOut() {
  return &mProcMatrixOut;
}

char *CEplStackWrapper::getProcImageIn() {
  return mAppProcessImageIn;
}

char *CEplStackWrapper::getProcImageOut() {
  return mAppProcessImageOut;
}

void CEplStackWrapper::waitUntilOperational(bool paWait) {
  mInitWait = paWait;
}

void CEplStackWrapper::registerCallback(IEplCNCallback *paCallback) {
  mSync.lock();
  // a function block that receives INIT again must not be called twice per cycle
  if (std::find(mCallbackList.begin(), mCallbackList.end(), paCallback) == mCallbackList.end()) {
    mCallbackList.push_back(paCallback);
  }
  mSync.unlock();
}

void CEplStackWrapper::executeAllCallbacks() {
  mSync.lock();
  for (auto it = mCallbackList.begin(); it != mCallbackList.end(); ++it) {
    (*it)->cnSynchCallback();
  }
  mSync.unlock();
}

bool CEplStackWrapper::selectNetworkInterface(const char *paEthDeviceName, char *paDevName, size_t paDevNameSize) {
  if (paEthDeviceName == nullptr || *paEthDeviceName == '\0') {
    return false;
  }

  static tNetIfId interfaces[32];
  constexpr size_t cMaxInterfaces = sizeof(interfaces) / sizeof(interfaces[0]);
  size_t numInterfaces = cMaxInterfaces;
  if (tOplkError ret = oplk_enumerateNetworkInterfaces(interfaces, &numInterfaces); ret != kErrorOk) {
    DEVLOG_ERROR("[powerlink] oplk_enumerateNetworkInterfaces() failed: %s (0x%04X)\n", debugstr_getRetValStr(ret),
                 ret);
    return false;
  }
  // the Linux implementation reports all interfaces, even those that did not fit into the array
  if (numInterfaces > cMaxInterfaces) {
    DEVLOG_WARNING("[powerlink] Only the first %u network interfaces are considered\n",
                   static_cast<unsigned int>(cMaxInterfaces));
    numInterfaces = cMaxInterfaces;
  }

  char userMac[13];
  const bool userGaveMac = normalizeMac(paEthDeviceName, userMac);

  // an exact name match wins over a partial match, e.g., eth1 must not select eth10
  const tNetIfId *selected = nullptr;
  const tNetIfId *partialMatch = nullptr;
  for (size_t i = 0; i < numInterfaces; ++i) {
    const tNetIfId &netIf = interfaces[i];
    char ifMac[18];
    std::snprintf(ifMac, sizeof(ifMac), "%02X-%02X-%02X-%02X-%02X-%02X", netIf.aMacAddress[0], netIf.aMacAddress[1],
                  netIf.aMacAddress[2], netIf.aMacAddress[3], netIf.aMacAddress[4], netIf.aMacAddress[5]);
    DEVLOG_INFO("[powerlink] %u: %s (%s) %s\n", static_cast<unsigned int>(i), netIf.aDeviceName, ifMac,
                netIf.aDeviceDescription);

    if (selected != nullptr) {
      continue;
    }
    char ifMacNorm[13];
    if (userGaveMac) {
      if (normalizeMac(ifMac, ifMacNorm) && std::strcmp(ifMacNorm, userMac) == 0) {
        selected = &netIf;
      }
    } else if (std::strcmp(netIf.aDeviceName, paEthDeviceName) == 0) {
      selected = &netIf;
    } else if (partialMatch == nullptr && (std::strstr(netIf.aDeviceDescription, paEthDeviceName) != nullptr ||
                                           std::strstr(netIf.aDeviceName, paEthDeviceName) != nullptr)) {
      partialMatch = &netIf;
    }
  }
  if (selected == nullptr) {
    selected = partialMatch;
  }

  if (selected == nullptr) {
    return false;
  }
  DEVLOG_INFO("[powerlink] Chosen Ethernet card: %s %s\n", selected->aDeviceName, selected->aDeviceDescription);
  std::strncpy(paDevName, selected->aDeviceName, paDevNameSize - 1);
  paDevName[paDevNameSize - 1] = '\0';
  return true;
}

namespace {
  /*! \brief Event callback function called by the openPOWERLINK API layer within the user part (low priority).
   */
  tOplkError appCbEvent(tOplkApiEventType paEventType, const tOplkApiEventArg *paEventArg, void *) {
    tOplkError ret = kErrorOk;

    switch (paEventType) {
      case kOplkApiEventNmtStateChange: {
        const tEventNmtStateChange &stateChange = paEventArg->nmtStateChange;
        DEVLOG_DEBUG("[powerlink] StateChangeEvent(0x%X) originating event = 0x%X (%s)\n", stateChange.newNmtState,
                     stateChange.nmtEvent, debugstr_getNmtStateStr(stateChange.newNmtState));
        if (stateChange.newNmtState == kNmtGsOff) {
          // NMT state machine was shut down because of a user request or a critical stack error
          ret = kErrorShutdown;
        }
        break;
      }

      case kOplkApiEventCriticalError:
      case kOplkApiEventWarning: {
        // error or warning occurred within the stack or the application;
        // on error the API layer stops the NMT state machine
        const tEventError &error = paEventArg->internalError;
        DEVLOG_ERROR("[powerlink] Err/Warn: Source = %s (%02X) OplkError = %s (0x%03X)\n",
                     debugstr_getEventSourceStr(error.eventSource), error.eventSource,
                     debugstr_getRetValStr(error.oplkError), error.oplkError);
        break;
      }

      case kOplkApiEventHistoryEntry: {
        const tErrHistoryEntry &entry = paEventArg->errorHistoryEntry;
        DEVLOG_DEBUG("[powerlink] HistoryEntry: Type=0x%04X Code=0x%04X (%s)\n", entry.entryType, entry.errorCode,
                     debugstr_getEmergErrCodeStr(entry.errorCode));
        break;
      }

      case kOplkApiEventNode: {
        const tOplkApiEventNode &node = paEventArg->nodeEvent;
        DEVLOG_DEBUG("[powerlink] Node=0x%X: %s, NmtState=%s\n", node.nodeId,
                     debugstr_getNmtNodeEventTypeStr(node.nodeEvent), debugstr_getNmtStateStr(node.nmtState));
        if (node.nodeEvent == kNmtNodeEventNmtState && node.nmtState == kNmtCsOperational) {
          DEVLOG_INFO("[powerlink] Node 0x%X operational, init finished\n", node.nodeId);
          CEplStackWrapper::getInstance().setOperational();
        } else if (node.nodeEvent == kNmtNodeEventError) {
          DEVLOG_ERROR("[powerlink] Node=0x%X, Error=0x%X (%s)\n", node.nodeId, node.errorCode,
                       debugstr_getEmergErrCodeStr(node.errorCode));
        }
        break;
      }

      case kOplkApiEventCfmProgress: {
        const tCfmEventCnProgress &progress = paEventArg->cfmProgress;
        DEVLOG_DEBUG("[powerlink] Node=0x%X, CFM-Progress: Object 0x%X/%u, %zu/%zu Bytes\n", progress.nodeId,
                     progress.objectIndex, progress.objectSubIndex, progress.bytesDownloaded,
                     progress.totalNumberOfBytes);
        if (progress.sdoAbortCode != 0 || progress.error != kErrorOk) {
          DEVLOG_ERROR("[powerlink] Node=0x%X, CFM: SDO Abort=0x%X (%s), Error=0x%X\n", progress.nodeId,
                       progress.sdoAbortCode, debugstr_getAbortCodeStr(progress.sdoAbortCode), progress.error);
        }
        break;
      }

      case kOplkApiEventCfmResult: {
        const tOplkApiEventCfmResult &result = paEventArg->cfmResult;
        DEVLOG_DEBUG("[powerlink] Node=0x%X, CfmResult=%s\n", result.nodeId,
                     debugstr_getNmtNodeCommandTypeStr(result.nodeCommand));
        break;
      }

      default: break;
    }

    return ret;
  }

  /*! \brief Sync callback, called by the stack within the kernel part (high priority).
   *
   * Reads the inputs from the stack, lets the function blocks process them and hands the
   * outputs back to the stack.
   */
  tOplkError appCbSync() {
    CEplStackWrapper &wrapper = CEplStackWrapper::getInstance();
    // an image of size 0 is not allocated by the stack, e.g., a node without inputs or outputs
    if (wrapper.getProcImageOut() != nullptr) {
      if (tOplkError ret = oplk_exchangeProcessImageOut(); ret != kErrorOk) {
        return ret;
      }
    }

    wrapper.executeAllCallbacks();

    if (wrapper.getProcImageIn() != nullptr) {
      return oplk_exchangeProcessImageIn();
    }
    return kErrorOk;
  }
} // namespace

} // namespace forte::powerlink
