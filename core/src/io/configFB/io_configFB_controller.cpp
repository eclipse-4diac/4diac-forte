/*******************************************************************************
 * Copyright (c) 2017 - 2018 fortiss GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Johannes Messmer - initial API and implementation and/or initial documentation
 *   Jose Cabral - Cleaning of namespaces
 *   Malte Grave - Fixed the destructor cleanup phase
 *******************************************************************************/

#include "forte/resource.h"
#include "forte/device.h"
#include "forte/util/devlog.h"
#include "forte/io/configFB/io_configFB_controller.h"

namespace forte::io {
  int IOConfigFBController::smMaxErrors = 5;

  const CIEC_WSTRING IOConfigFBController::scmOK("OK");
  const CIEC_WSTRING IOConfigFBController::scmInitializing("Waiting for initialization..");
  const CIEC_WSTRING IOConfigFBController::scmFailedToInit("Failed to initialize controller.");
  const CIEC_WSTRING IOConfigFBController::scmStopped("Stopped");

  IOConfigFBController::IOConfigFBController(CFBContainer &paContainer,
                                             const SFBInterfaceSpec &paInterfaceSpec,
                                             const StringId paInstanceNameId) :
      IOConfigFBBase(paContainer, paInterfaceSpec, paInstanceNameId),
      mStarting(false),
      mErrorCounter(0),
      mController(nullptr),
      mPerformRestart(false) {
  }

  void IOConfigFBController::executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) {
    if (cgExternalEventID == paEIID) {
      processControllerNotification(paECET);
    } else if (scmEventINITID == paEIID) {
      if (true == QI()) {
        if (!init(paECET)) {
          QO() = false_BOOL;
          sendOutputEvent(scmEventINITOID, paECET);
        }
      } else {
        deInit(paECET);
        QO() = false_BOOL;
        sendOutputEvent(scmEventINITOID, paECET);
      }
    }
  }

  void IOConfigFBController::processControllerNotification(CEventChainExecutionThread *const paECET) {
    if (nullptr == mController) {
      // a notification queued before stopped() deleted the controller
      DEVLOG_WARNING("[IOConfigFBController] Notification for a stopped controller is dropped.\n");
      return;
    }
    const IODeviceController::NotificationType type = mController->mNotificationType;
    const bool handled = handleNotification(type, mController->mNotificationAttachment, paECET);
    // handling an error can stop the controller
    if (nullptr != mController) {
      mController->mNotificationHandled = handled;
    }
    if (!handled) {
      DEVLOG_ERROR("[IOConfigFBController] Notification of type %d has not been handled.\n", static_cast<int>(type));
    }
  }

  bool IOConfigFBController::handleNotification(IODeviceController::NotificationType paType,
                                                const void *paAttachment,
                                                CEventChainExecutionThread *const paECET) {
    switch (paType) {
      case IODeviceController::NotificationType::Error:
        onError(paECET);
        if (mStarting) {
          if (nullptr == paAttachment) {
            STATUS() = scmFailedToInit;
          } else {
            STATUS() = CIEC_WSTRING((const char *) paAttachment);
          }

          DEVLOG_ERROR("[IOConfigFBController] Failed to initialize controller. Reason: %s\n", STATUS().getValue());
        } else {
          STATUS() = CIEC_WSTRING((const char *) paAttachment);

          DEVLOG_ERROR("[IOConfigFBController] Runtime error. Reason: %s\n", STATUS().getValue());
        }
        return true;
      case IODeviceController::NotificationType::Success:
        if (mStarting) {
          onStartup(paECET);
          return true;
        }
        return false;
      default: return false;
    }
  }

  void IOConfigFBController::onError(CEventChainExecutionThread *const paECET, bool paIsFatal) {
    mErrorCounter++;
    mPerformRestart = mErrorCounter < smMaxErrors;

    // ReInit IOConfigFBController
    if (mPerformRestart) {
      deInit(paECET);
    } else {
      mStarting = false;
      QO() = false_BOOL;
      sendOutputEvent(scmEventINITOID, paECET);

      if (paIsFatal) {
        deInit(paECET);
      } else {
        // Reset error counter if it was not a fatal error
        mErrorCounter = 0;
      }
    }
  }

  bool IOConfigFBController::init(CEventChainExecutionThread *const paECET, int paDelay) {
    if (mController != nullptr) {
      DEVLOG_ERROR("[IOConfigFBController] IOConfigFBController has already been initialized.\n");
      return false;
    }

    mController = createDeviceController(getDevice()->getDeviceExecution());
    if (mController == nullptr) {
      DEVLOG_ERROR("[IOConfigFBController] Failed to create controller.\n");
      return false;
    }

    mController->mDelegate = this;
    mController->setInitDelay(paDelay);

    mStarting = true;
    STATUS() = scmInitializing;

    setConfig();

    setEventChainExecutor(paECET);
    mController->start();

    return true;
  }

  void IOConfigFBController::initHandle(IODeviceController::HandleDescriptor &paHandleDescriptor) {
    if (paHandleDescriptor.mId.empty()) {
      return;
    }

    mController->addHandle(paHandleDescriptor);
  }

  void IOConfigFBController::onStartup(CEventChainExecutionThread *const paECET) {
    started(paECET);
  }

  void IOConfigFBController::started(CEventChainExecutionThread *const paECET, const char *paError) {
    if (paError != nullptr) {
      STATUS() = CIEC_WSTRING(paError);
      DEVLOG_ERROR("[IOConfigFBController] Failed to start. Reason: %s\n", STATUS().getValue());
      return onError(paECET, false);
    }

    mErrorCounter = 0;
    mStarting = false;

    QO() = true_BOOL;
    STATUS() = CIEC_WSTRING(scmOK);
    sendOutputEvent(scmEventINITOID, paECET);
  }

  void IOConfigFBController::onStop(CEventChainExecutionThread *const paECET) {
    stopped(paECET);
  }

  void IOConfigFBController::deinitialize() {
    mPerformRestart = false;
    stopped(nullptr);
    IOConfigFBBase::deinitialize();
  }

  void IOConfigFBController::deInit(CEventChainExecutionThread *const paECET) {
    if (nullptr == mController) {
      DEVLOG_ERROR("[IOConfigFBController] IOConfigFBController has already been stopped.\n");
      return;
    }
    onStop(paECET);
  }

  void IOConfigFBController::stopped(CEventChainExecutionThread *const paECET) {
    if (mController == nullptr) {
      return;
    }
    mController->mDelegate = nullptr;
    if (mController->isAlive()) {
      mController->end();
    }
    delete mController;
    mController = nullptr;
    mStarting = false;

    STATUS() = scmStopped;

    if (mPerformRestart) {
      mPerformRestart = false;
      init(paECET, mErrorCounter);
    }
  }
} // namespace forte::io
