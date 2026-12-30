/*******************************************************************************
 * Copyright (c) 2026 UniversalAutomation.org AISBL
 *
 * All rights reserved. This program and the accompanying materials
 * are made available under the terms of the Eclipse Public License v2.0
 * which accompanies this distribution, and is available at
 * http://www.eclipse.org/legal/epl-v20.html
 *
 * Contributors:
 *   Israilov Sardor
 *******************************************************************************/
#pragma once

#include "forte/funcbloc.h"
#include "forte/datatypes/forte_bool.h"
#include "forte/datatypes/forte_string.h"
#include "forte/datatypes/forte_wstring.h"
#include "IORevPiBusAdapter.h"
#include "forte/io/configFB/io_slave_multi.h"

namespace forte::eclipse4diac::io::revpi {

  /*! @brief Configuration FB for the RevPi MIO module (piControl module type 118)
   *
   * Maps 4 digital I/Os, 4 pulse/PWM channels, 8 analog inputs and 8 analog outputs to IO handle IDs.
   * Only the cyclic process image is mapped. The MIO configuration (IO modes, filter, logic levels, ...)
   * is part of the piCtory device configuration.
   */
  class FORTE_IORevPiMIO : public ::forte::io::IOConfigFBMultiSlave {
      DECLARE_FIRMWARE_FB(FORTE_IORevPiMIO)

    private:
      static const TEventID scmEventMAPID = 0;
      static const TEventID scmEventMAPOID = 0;
      static const TEventID scmEventINDID = 1;
      static const int scmBusAdapterInAdpNum = 0;
      static const int scmBusAdapterOutAdpNum = 1;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;
      void setInitialValues() override;

      static const TForteUInt8 scmSlaveConfigurationIO[];
      static const TForteUInt8 scmSlaveConfigurationIONum;

    public:
      FORTE_IORevPiMIO(const forte::StringId paInstanceNameId, CFBContainer &paContainer);

      virtual ~FORTE_IORevPiMIO() {};

      CIEC_BOOL var_QI;
      CIEC_STRING var_DigitalInput_1;
      CIEC_STRING var_DigitalInput_2;
      CIEC_STRING var_DigitalInput_3;
      CIEC_STRING var_DigitalInput_4;
      CIEC_STRING var_DutyCycle_PulseLength_1;
      CIEC_STRING var_DutyCycle_PulseLength_2;
      CIEC_STRING var_DutyCycle_PulseLength_3;
      CIEC_STRING var_DutyCycle_PulseLength_4;
      CIEC_STRING var_Fpwm_PulseCount_1;
      CIEC_STRING var_Fpwm_PulseCount_2;
      CIEC_STRING var_Fpwm_PulseCount_3;
      CIEC_STRING var_Fpwm_PulseCount_4;
      CIEC_STRING var_AnalogInputLogicLevel_1;
      CIEC_STRING var_AnalogInputLogicLevel_2;
      CIEC_STRING var_AnalogInputLogicLevel_3;
      CIEC_STRING var_AnalogInputLogicLevel_4;
      CIEC_STRING var_AnalogInputLogicLevel_5;
      CIEC_STRING var_AnalogInputLogicLevel_6;
      CIEC_STRING var_AnalogInputLogicLevel_7;
      CIEC_STRING var_AnalogInputLogicLevel_8;
      CIEC_STRING var_AnalogInput_1;
      CIEC_STRING var_AnalogInput_2;
      CIEC_STRING var_AnalogInput_3;
      CIEC_STRING var_AnalogInput_4;
      CIEC_STRING var_AnalogInput_5;
      CIEC_STRING var_AnalogInput_6;
      CIEC_STRING var_AnalogInput_7;
      CIEC_STRING var_AnalogInput_8;
      CIEC_STRING var_DigitalOutput_1;
      CIEC_STRING var_DigitalOutput_2;
      CIEC_STRING var_DigitalOutput_3;
      CIEC_STRING var_DigitalOutput_4;
      CIEC_STRING var_PwmDutycycle_1;
      CIEC_STRING var_PwmDutycycle_2;
      CIEC_STRING var_PwmDutycycle_3;
      CIEC_STRING var_PwmDutycycle_4;
      CIEC_STRING var_AnalogOutputLogicLevel_1;
      CIEC_STRING var_AnalogOutputLogicLevel_2;
      CIEC_STRING var_AnalogOutputLogicLevel_3;
      CIEC_STRING var_AnalogOutputLogicLevel_4;
      CIEC_STRING var_AnalogOutputLogicLevel_5;
      CIEC_STRING var_AnalogOutputLogicLevel_6;
      CIEC_STRING var_AnalogOutputLogicLevel_7;
      CIEC_STRING var_AnalogOutputLogicLevel_8;
      CIEC_STRING var_AnalogOutput_1;
      CIEC_STRING var_AnalogOutput_2;
      CIEC_STRING var_AnalogOutput_3;
      CIEC_STRING var_AnalogOutput_4;
      CIEC_STRING var_AnalogOutput_5;
      CIEC_STRING var_AnalogOutput_6;
      CIEC_STRING var_AnalogOutput_7;
      CIEC_STRING var_AnalogOutput_8;

      CIEC_BOOL var_QO;
      CIEC_WSTRING var_STATUS;

      CEventConnection conn_MAPO;
      CEventConnection conn_IND;

      CDataConnection *conn_QI;
      CDataConnection *conn_DigitalInput_1;
      CDataConnection *conn_DigitalInput_2;
      CDataConnection *conn_DigitalInput_3;
      CDataConnection *conn_DigitalInput_4;
      CDataConnection *conn_DutyCycle_PulseLength_1;
      CDataConnection *conn_DutyCycle_PulseLength_2;
      CDataConnection *conn_DutyCycle_PulseLength_3;
      CDataConnection *conn_DutyCycle_PulseLength_4;
      CDataConnection *conn_Fpwm_PulseCount_1;
      CDataConnection *conn_Fpwm_PulseCount_2;
      CDataConnection *conn_Fpwm_PulseCount_3;
      CDataConnection *conn_Fpwm_PulseCount_4;
      CDataConnection *conn_AnalogInputLogicLevel_1;
      CDataConnection *conn_AnalogInputLogicLevel_2;
      CDataConnection *conn_AnalogInputLogicLevel_3;
      CDataConnection *conn_AnalogInputLogicLevel_4;
      CDataConnection *conn_AnalogInputLogicLevel_5;
      CDataConnection *conn_AnalogInputLogicLevel_6;
      CDataConnection *conn_AnalogInputLogicLevel_7;
      CDataConnection *conn_AnalogInputLogicLevel_8;
      CDataConnection *conn_AnalogInput_1;
      CDataConnection *conn_AnalogInput_2;
      CDataConnection *conn_AnalogInput_3;
      CDataConnection *conn_AnalogInput_4;
      CDataConnection *conn_AnalogInput_5;
      CDataConnection *conn_AnalogInput_6;
      CDataConnection *conn_AnalogInput_7;
      CDataConnection *conn_AnalogInput_8;
      CDataConnection *conn_DigitalOutput_1;
      CDataConnection *conn_DigitalOutput_2;
      CDataConnection *conn_DigitalOutput_3;
      CDataConnection *conn_DigitalOutput_4;
      CDataConnection *conn_PwmDutycycle_1;
      CDataConnection *conn_PwmDutycycle_2;
      CDataConnection *conn_PwmDutycycle_3;
      CDataConnection *conn_PwmDutycycle_4;
      CDataConnection *conn_AnalogOutputLogicLevel_1;
      CDataConnection *conn_AnalogOutputLogicLevel_2;
      CDataConnection *conn_AnalogOutputLogicLevel_3;
      CDataConnection *conn_AnalogOutputLogicLevel_4;
      CDataConnection *conn_AnalogOutputLogicLevel_5;
      CDataConnection *conn_AnalogOutputLogicLevel_6;
      CDataConnection *conn_AnalogOutputLogicLevel_7;
      CDataConnection *conn_AnalogOutputLogicLevel_8;
      CDataConnection *conn_AnalogOutput_1;
      CDataConnection *conn_AnalogOutput_2;
      CDataConnection *conn_AnalogOutput_3;
      CDataConnection *conn_AnalogOutput_4;
      CDataConnection *conn_AnalogOutput_5;
      CDataConnection *conn_AnalogOutput_6;
      CDataConnection *conn_AnalogOutput_7;
      CDataConnection *conn_AnalogOutput_8;

      COutDataConnection<CIEC_BOOL> conn_QO;
      COutDataConnection<CIEC_WSTRING> conn_STATUS;

      forte::CPlugPin<FORTE_IORevPiBusAdapter_Plug> var_BusAdapterOut;
      forte::CSocketPin<FORTE_IORevPiBusAdapter_Socket> var_BusAdapterIn;

      CIEC_ANY *getDI(size_t) override;
      CIEC_ANY *getDO(size_t) override;

      forte::IPlugPin *getPlugPinUnchecked(size_t) override;
      forte::ISocketPin *getSocketPinUnchecked(size_t) override;

      CEventConnection *getEOConUnchecked(TPortId) override;
      CDataConnection **getDIConUnchecked(TPortId) override;
      CDataConnection *getDOConUnchecked(TPortId) override;

      void evt_MAP(const CIEC_BOOL &paQI,
                   const CIEC_STRING &paDigitalInput_1,
                   const CIEC_STRING &paDigitalInput_2,
                   const CIEC_STRING &paDigitalInput_3,
                   const CIEC_STRING &paDigitalInput_4,
                   const CIEC_STRING &paDutyCycle_PulseLength_1,
                   const CIEC_STRING &paDutyCycle_PulseLength_2,
                   const CIEC_STRING &paDutyCycle_PulseLength_3,
                   const CIEC_STRING &paDutyCycle_PulseLength_4,
                   const CIEC_STRING &paFpwm_PulseCount_1,
                   const CIEC_STRING &paFpwm_PulseCount_2,
                   const CIEC_STRING &paFpwm_PulseCount_3,
                   const CIEC_STRING &paFpwm_PulseCount_4,
                   const CIEC_STRING &paAnalogInputLogicLevel_1,
                   const CIEC_STRING &paAnalogInputLogicLevel_2,
                   const CIEC_STRING &paAnalogInputLogicLevel_3,
                   const CIEC_STRING &paAnalogInputLogicLevel_4,
                   const CIEC_STRING &paAnalogInputLogicLevel_5,
                   const CIEC_STRING &paAnalogInputLogicLevel_6,
                   const CIEC_STRING &paAnalogInputLogicLevel_7,
                   const CIEC_STRING &paAnalogInputLogicLevel_8,
                   const CIEC_STRING &paAnalogInput_1,
                   const CIEC_STRING &paAnalogInput_2,
                   const CIEC_STRING &paAnalogInput_3,
                   const CIEC_STRING &paAnalogInput_4,
                   const CIEC_STRING &paAnalogInput_5,
                   const CIEC_STRING &paAnalogInput_6,
                   const CIEC_STRING &paAnalogInput_7,
                   const CIEC_STRING &paAnalogInput_8,
                   const CIEC_STRING &paDigitalOutput_1,
                   const CIEC_STRING &paDigitalOutput_2,
                   const CIEC_STRING &paDigitalOutput_3,
                   const CIEC_STRING &paDigitalOutput_4,
                   const CIEC_STRING &paPwmDutycycle_1,
                   const CIEC_STRING &paPwmDutycycle_2,
                   const CIEC_STRING &paPwmDutycycle_3,
                   const CIEC_STRING &paPwmDutycycle_4,
                   const CIEC_STRING &paAnalogOutputLogicLevel_1,
                   const CIEC_STRING &paAnalogOutputLogicLevel_2,
                   const CIEC_STRING &paAnalogOutputLogicLevel_3,
                   const CIEC_STRING &paAnalogOutputLogicLevel_4,
                   const CIEC_STRING &paAnalogOutputLogicLevel_5,
                   const CIEC_STRING &paAnalogOutputLogicLevel_6,
                   const CIEC_STRING &paAnalogOutputLogicLevel_7,
                   const CIEC_STRING &paAnalogOutputLogicLevel_8,
                   const CIEC_STRING &paAnalogOutput_1,
                   const CIEC_STRING &paAnalogOutput_2,
                   const CIEC_STRING &paAnalogOutput_3,
                   const CIEC_STRING &paAnalogOutput_4,
                   const CIEC_STRING &paAnalogOutput_5,
                   const CIEC_STRING &paAnalogOutput_6,
                   const CIEC_STRING &paAnalogOutput_7,
                   const CIEC_STRING &paAnalogOutput_8,
                   CAnyBitOutputParameter<CIEC_BOOL> paQO,
                   COutputParameter<CIEC_WSTRING> paSTATUS) {
        COutputGuard guard_paQO(paQO);
        COutputGuard guard_paSTATUS(paSTATUS);
        var_QI = paQI;
        var_DigitalInput_1 = paDigitalInput_1;
        var_DigitalInput_2 = paDigitalInput_2;
        var_DigitalInput_3 = paDigitalInput_3;
        var_DigitalInput_4 = paDigitalInput_4;
        var_DutyCycle_PulseLength_1 = paDutyCycle_PulseLength_1;
        var_DutyCycle_PulseLength_2 = paDutyCycle_PulseLength_2;
        var_DutyCycle_PulseLength_3 = paDutyCycle_PulseLength_3;
        var_DutyCycle_PulseLength_4 = paDutyCycle_PulseLength_4;
        var_Fpwm_PulseCount_1 = paFpwm_PulseCount_1;
        var_Fpwm_PulseCount_2 = paFpwm_PulseCount_2;
        var_Fpwm_PulseCount_3 = paFpwm_PulseCount_3;
        var_Fpwm_PulseCount_4 = paFpwm_PulseCount_4;
        var_AnalogInputLogicLevel_1 = paAnalogInputLogicLevel_1;
        var_AnalogInputLogicLevel_2 = paAnalogInputLogicLevel_2;
        var_AnalogInputLogicLevel_3 = paAnalogInputLogicLevel_3;
        var_AnalogInputLogicLevel_4 = paAnalogInputLogicLevel_4;
        var_AnalogInputLogicLevel_5 = paAnalogInputLogicLevel_5;
        var_AnalogInputLogicLevel_6 = paAnalogInputLogicLevel_6;
        var_AnalogInputLogicLevel_7 = paAnalogInputLogicLevel_7;
        var_AnalogInputLogicLevel_8 = paAnalogInputLogicLevel_8;
        var_AnalogInput_1 = paAnalogInput_1;
        var_AnalogInput_2 = paAnalogInput_2;
        var_AnalogInput_3 = paAnalogInput_3;
        var_AnalogInput_4 = paAnalogInput_4;
        var_AnalogInput_5 = paAnalogInput_5;
        var_AnalogInput_6 = paAnalogInput_6;
        var_AnalogInput_7 = paAnalogInput_7;
        var_AnalogInput_8 = paAnalogInput_8;
        var_DigitalOutput_1 = paDigitalOutput_1;
        var_DigitalOutput_2 = paDigitalOutput_2;
        var_DigitalOutput_3 = paDigitalOutput_3;
        var_DigitalOutput_4 = paDigitalOutput_4;
        var_PwmDutycycle_1 = paPwmDutycycle_1;
        var_PwmDutycycle_2 = paPwmDutycycle_2;
        var_PwmDutycycle_3 = paPwmDutycycle_3;
        var_PwmDutycycle_4 = paPwmDutycycle_4;
        var_AnalogOutputLogicLevel_1 = paAnalogOutputLogicLevel_1;
        var_AnalogOutputLogicLevel_2 = paAnalogOutputLogicLevel_2;
        var_AnalogOutputLogicLevel_3 = paAnalogOutputLogicLevel_3;
        var_AnalogOutputLogicLevel_4 = paAnalogOutputLogicLevel_4;
        var_AnalogOutputLogicLevel_5 = paAnalogOutputLogicLevel_5;
        var_AnalogOutputLogicLevel_6 = paAnalogOutputLogicLevel_6;
        var_AnalogOutputLogicLevel_7 = paAnalogOutputLogicLevel_7;
        var_AnalogOutputLogicLevel_8 = paAnalogOutputLogicLevel_8;
        var_AnalogOutput_1 = paAnalogOutput_1;
        var_AnalogOutput_2 = paAnalogOutput_2;
        var_AnalogOutput_3 = paAnalogOutput_3;
        var_AnalogOutput_4 = paAnalogOutput_4;
        var_AnalogOutput_5 = paAnalogOutput_5;
        var_AnalogOutput_6 = paAnalogOutput_6;
        var_AnalogOutput_7 = paAnalogOutput_7;
        var_AnalogOutput_8 = paAnalogOutput_8;
        executeEvent(scmEventMAPID, nullptr);
        *paQO = var_QO;
        *paSTATUS = var_STATUS;
      }

      void operator()(const CIEC_BOOL &paQI,
                      const CIEC_STRING &paDigitalInput_1,
                      const CIEC_STRING &paDigitalInput_2,
                      const CIEC_STRING &paDigitalInput_3,
                      const CIEC_STRING &paDigitalInput_4,
                      const CIEC_STRING &paDutyCycle_PulseLength_1,
                      const CIEC_STRING &paDutyCycle_PulseLength_2,
                      const CIEC_STRING &paDutyCycle_PulseLength_3,
                      const CIEC_STRING &paDutyCycle_PulseLength_4,
                      const CIEC_STRING &paFpwm_PulseCount_1,
                      const CIEC_STRING &paFpwm_PulseCount_2,
                      const CIEC_STRING &paFpwm_PulseCount_3,
                      const CIEC_STRING &paFpwm_PulseCount_4,
                      const CIEC_STRING &paAnalogInputLogicLevel_1,
                      const CIEC_STRING &paAnalogInputLogicLevel_2,
                      const CIEC_STRING &paAnalogInputLogicLevel_3,
                      const CIEC_STRING &paAnalogInputLogicLevel_4,
                      const CIEC_STRING &paAnalogInputLogicLevel_5,
                      const CIEC_STRING &paAnalogInputLogicLevel_6,
                      const CIEC_STRING &paAnalogInputLogicLevel_7,
                      const CIEC_STRING &paAnalogInputLogicLevel_8,
                      const CIEC_STRING &paAnalogInput_1,
                      const CIEC_STRING &paAnalogInput_2,
                      const CIEC_STRING &paAnalogInput_3,
                      const CIEC_STRING &paAnalogInput_4,
                      const CIEC_STRING &paAnalogInput_5,
                      const CIEC_STRING &paAnalogInput_6,
                      const CIEC_STRING &paAnalogInput_7,
                      const CIEC_STRING &paAnalogInput_8,
                      const CIEC_STRING &paDigitalOutput_1,
                      const CIEC_STRING &paDigitalOutput_2,
                      const CIEC_STRING &paDigitalOutput_3,
                      const CIEC_STRING &paDigitalOutput_4,
                      const CIEC_STRING &paPwmDutycycle_1,
                      const CIEC_STRING &paPwmDutycycle_2,
                      const CIEC_STRING &paPwmDutycycle_3,
                      const CIEC_STRING &paPwmDutycycle_4,
                      const CIEC_STRING &paAnalogOutputLogicLevel_1,
                      const CIEC_STRING &paAnalogOutputLogicLevel_2,
                      const CIEC_STRING &paAnalogOutputLogicLevel_3,
                      const CIEC_STRING &paAnalogOutputLogicLevel_4,
                      const CIEC_STRING &paAnalogOutputLogicLevel_5,
                      const CIEC_STRING &paAnalogOutputLogicLevel_6,
                      const CIEC_STRING &paAnalogOutputLogicLevel_7,
                      const CIEC_STRING &paAnalogOutputLogicLevel_8,
                      const CIEC_STRING &paAnalogOutput_1,
                      const CIEC_STRING &paAnalogOutput_2,
                      const CIEC_STRING &paAnalogOutput_3,
                      const CIEC_STRING &paAnalogOutput_4,
                      const CIEC_STRING &paAnalogOutput_5,
                      const CIEC_STRING &paAnalogOutput_6,
                      const CIEC_STRING &paAnalogOutput_7,
                      const CIEC_STRING &paAnalogOutput_8,
                      CAnyBitOutputParameter<CIEC_BOOL> paQO,
                      COutputParameter<CIEC_WSTRING> paSTATUS) {
        evt_MAP(paQI, paDigitalInput_1, paDigitalInput_2, paDigitalInput_3, paDigitalInput_4, paDutyCycle_PulseLength_1, paDutyCycle_PulseLength_2, paDutyCycle_PulseLength_3, paDutyCycle_PulseLength_4, paFpwm_PulseCount_1, paFpwm_PulseCount_2, paFpwm_PulseCount_3, paFpwm_PulseCount_4, paAnalogInputLogicLevel_1, paAnalogInputLogicLevel_2, paAnalogInputLogicLevel_3, paAnalogInputLogicLevel_4, paAnalogInputLogicLevel_5, paAnalogInputLogicLevel_6, paAnalogInputLogicLevel_7, paAnalogInputLogicLevel_8, paAnalogInput_1, paAnalogInput_2, paAnalogInput_3, paAnalogInput_4, paAnalogInput_5, paAnalogInput_6, paAnalogInput_7, paAnalogInput_8, paDigitalOutput_1, paDigitalOutput_2, paDigitalOutput_3, paDigitalOutput_4, paPwmDutycycle_1, paPwmDutycycle_2, paPwmDutycycle_3, paPwmDutycycle_4, paAnalogOutputLogicLevel_1, paAnalogOutputLogicLevel_2, paAnalogOutputLogicLevel_3, paAnalogOutputLogicLevel_4, paAnalogOutputLogicLevel_5, paAnalogOutputLogicLevel_6, paAnalogOutputLogicLevel_7, paAnalogOutputLogicLevel_8, paAnalogOutput_1, paAnalogOutput_2, paAnalogOutput_3, paAnalogOutput_4, paAnalogOutput_5, paAnalogOutput_6, paAnalogOutput_7, paAnalogOutput_8, paQO, paSTATUS);
      }

    protected:
      void initHandles();
  };

} // namespace forte::eclipse4diac::io::revpi
