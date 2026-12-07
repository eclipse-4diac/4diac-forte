/*******************************************************************************
 * Copyright (c) 2017 fortiss GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Johannes Messmer - initial API and implementation and/or initial documentation
 *   Jose Cabral - Cleaning of namespaces
 *******************************************************************************/

#pragma once

#include "forte/arch/forte_sync.h"
#include "forte/io/configFB/io_configFB_controller.h"
#include "forte/io/configFB/io_adapter_multi.h"

namespace forte::io {

  class IOConfigFBMultiMaster;

  class IOConfigFBMultiMaster : public IOConfigFBController {
    public:
      IOConfigFBMultiMaster(CFBContainer &paContainer,
                            const SFBInterfaceSpec &paInterfaceSpec,
                            const StringId paInstanceNameId);

      ~IOConfigFBMultiMaster() override;

      static IOConfigFBMultiMaster *getMasterById(TForteUInt16 paId);

      using IOConfigFBController::initHandle;

    protected:
      IOConfigFBMultiAdapter &BusAdapterOut() {
        return (*static_cast<IOConfigFBMultiAdapter *>(getPlugPinUnchecked(0)->getAdapterBlock()));
      }

      void onStartup(CEventChainExecutionThread *const paECET) override;

      void onStop(CEventChainExecutionThread *const paECET) override;

      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;

    private:
      /*! Process-wide list of live multi masters. It is allocated on the heap and never destroyed,
       *  because masters can still be destroyed during static destruction at exit. */
      static std::vector<IOConfigFBMultiMaster *> *const smInstances;

      /*! Guards #smInstances and #smInstancesIncrement. It is allocated on the heap and never
       *  destroyed for the same reason as #smInstances. */
      static arch::CSyncObject *const smInstancesSync;

      static TForteUInt16 smInstancesIncrement;

      TForteUInt16 mId;

      static const char *const scmFailedToInitSlaves;
  };

} // namespace forte::io
