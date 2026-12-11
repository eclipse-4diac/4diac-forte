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

#include "IORevPiMIO.h"

using namespace forte::literals;

#include "../RevPiController.h"

namespace forte::eclipse4diac::io::revpi {

  DEFINE_FIRMWARE_FB(FORTE_IORevPiMIO, "eclipse4diac::io::revpi::IORevPiMIO"_STRID)

  namespace {
    // piControl module type of the RevPi MIO (KUNBUS_FW_DESCR_TYP_PI_MIO)
    constexpr int cModuleType = 118;

    // Process image layout of the MIO, relative to the module's input/output offset.
    // Bit channels share one byte (offset) and are selected by their bit position.
    struct ChannelLayout {
        forte::io::IOMapper::Direction mDirection;
        CIEC_ANY::EDataTypeID mType;
        uint8_t mOffset;
        uint8_t mBit;
    };

    constexpr std::array<ChannelLayout, 52> cChannelLayout{{
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 0, 0}, // DigitalInput_1
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 0, 1}, // DigitalInput_2
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 0, 2}, // DigitalInput_3
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 0, 3}, // DigitalInput_4
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 1, 0}, // DutyCycle_PulseLength_1
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 3, 0}, // DutyCycle_PulseLength_2
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 5, 0}, // DutyCycle_PulseLength_3
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 7, 0}, // DutyCycle_PulseLength_4
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 9, 0}, // Fpwm_PulseCount_1
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 11, 0}, // Fpwm_PulseCount_2
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 13, 0}, // Fpwm_PulseCount_3
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 15, 0}, // Fpwm_PulseCount_4
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 0}, // AnalogInputLogicLevel_1
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 1}, // AnalogInputLogicLevel_2
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 2}, // AnalogInputLogicLevel_3
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 3}, // AnalogInputLogicLevel_4
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 4}, // AnalogInputLogicLevel_5
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 5}, // AnalogInputLogicLevel_6
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 6}, // AnalogInputLogicLevel_7
        {forte::io::IOMapper::In, CIEC_ANY::e_BOOL, 17, 7}, // AnalogInputLogicLevel_8
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 18, 0}, // AnalogInput_1
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 20, 0}, // AnalogInput_2
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 22, 0}, // AnalogInput_3
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 24, 0}, // AnalogInput_4
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 26, 0}, // AnalogInput_5
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 28, 0}, // AnalogInput_6
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 30, 0}, // AnalogInput_7
        {forte::io::IOMapper::In, CIEC_ANY::e_WORD, 32, 0}, // AnalogInput_8
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 0, 0}, // DigitalOutput_1
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 0, 1}, // DigitalOutput_2
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 0, 2}, // DigitalOutput_3
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 0, 3}, // DigitalOutput_4
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 1, 0}, // PwmDutycycle_1
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 3, 0}, // PwmDutycycle_2
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 5, 0}, // PwmDutycycle_3
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 7, 0}, // PwmDutycycle_4
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 0}, // AnalogOutputLogicLevel_1
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 1}, // AnalogOutputLogicLevel_2
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 2}, // AnalogOutputLogicLevel_3
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 3}, // AnalogOutputLogicLevel_4
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 4}, // AnalogOutputLogicLevel_5
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 5}, // AnalogOutputLogicLevel_6
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 6}, // AnalogOutputLogicLevel_7
        {forte::io::IOMapper::Out, CIEC_ANY::e_BOOL, 9, 7}, // AnalogOutputLogicLevel_8
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 11, 0}, // AnalogOutput_1
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 13, 0}, // AnalogOutput_2
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 15, 0}, // AnalogOutput_3
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 17, 0}, // AnalogOutput_4
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 19, 0}, // AnalogOutput_5
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 21, 0}, // AnalogOutput_6
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 23, 0}, // AnalogOutput_7
        {forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 25, 0}, // AnalogOutput_8
    }};

    const auto cDataInputNames = std::array{"QI"_STRID,
                                            "DigitalInput_1"_STRID,
                                            "DigitalInput_2"_STRID,
                                            "DigitalInput_3"_STRID,
                                            "DigitalInput_4"_STRID,
                                            "DutyCycle_PulseLength_1"_STRID,
                                            "DutyCycle_PulseLength_2"_STRID,
                                            "DutyCycle_PulseLength_3"_STRID,
                                            "DutyCycle_PulseLength_4"_STRID,
                                            "Fpwm_PulseCount_1"_STRID,
                                            "Fpwm_PulseCount_2"_STRID,
                                            "Fpwm_PulseCount_3"_STRID,
                                            "Fpwm_PulseCount_4"_STRID,
                                            "AnalogInputLogicLevel_1"_STRID,
                                            "AnalogInputLogicLevel_2"_STRID,
                                            "AnalogInputLogicLevel_3"_STRID,
                                            "AnalogInputLogicLevel_4"_STRID,
                                            "AnalogInputLogicLevel_5"_STRID,
                                            "AnalogInputLogicLevel_6"_STRID,
                                            "AnalogInputLogicLevel_7"_STRID,
                                            "AnalogInputLogicLevel_8"_STRID,
                                            "AnalogInput_1"_STRID,
                                            "AnalogInput_2"_STRID,
                                            "AnalogInput_3"_STRID,
                                            "AnalogInput_4"_STRID,
                                            "AnalogInput_5"_STRID,
                                            "AnalogInput_6"_STRID,
                                            "AnalogInput_7"_STRID,
                                            "AnalogInput_8"_STRID,
                                            "DigitalOutput_1"_STRID,
                                            "DigitalOutput_2"_STRID,
                                            "DigitalOutput_3"_STRID,
                                            "DigitalOutput_4"_STRID,
                                            "PwmDutycycle_1"_STRID,
                                            "PwmDutycycle_2"_STRID,
                                            "PwmDutycycle_3"_STRID,
                                            "PwmDutycycle_4"_STRID,
                                            "AnalogOutputLogicLevel_1"_STRID,
                                            "AnalogOutputLogicLevel_2"_STRID,
                                            "AnalogOutputLogicLevel_3"_STRID,
                                            "AnalogOutputLogicLevel_4"_STRID,
                                            "AnalogOutputLogicLevel_5"_STRID,
                                            "AnalogOutputLogicLevel_6"_STRID,
                                            "AnalogOutputLogicLevel_7"_STRID,
                                            "AnalogOutputLogicLevel_8"_STRID,
                                            "AnalogOutput_1"_STRID,
                                            "AnalogOutput_2"_STRID,
                                            "AnalogOutput_3"_STRID,
                                            "AnalogOutput_4"_STRID,
                                            "AnalogOutput_5"_STRID,
                                            "AnalogOutput_6"_STRID,
                                            "AnalogOutput_7"_STRID,
                                            "AnalogOutput_8"_STRID};
    const auto cDataOutputNames = std::array{"QO"_STRID, "STATUS"_STRID};
    const auto cEventInputNames = std::array{"MAP"_STRID};
    const auto cEventOutputNames = std::array{"MAPO"_STRID, "IND"_STRID};
    const auto cSocketNameIds = std::array{"BusAdapterIn"_STRID};
    const auto cPlugNameIds = std::array{"BusAdapterOut"_STRID};

    const SFBInterfaceSpec cFBInterfaceSpec = {
        .mEINames = cEventInputNames,
        .mEITypeNames = {},
        .mEONames = cEventOutputNames,
        .mEOTypeNames = {},
        .mDINames = cDataInputNames,
        .mDONames = cDataOutputNames,
        .mDIONames = {},
        .mSocketNames = cSocketNameIds,
        .mPlugNames = cPlugNameIds,
    };
  } // namespace

  const TForteUInt8 FORTE_IORevPiMIO::scmSlaveConfigurationIO[] = {};
  const TForteUInt8 FORTE_IORevPiMIO::scmSlaveConfigurationIONum = 0;

  FORTE_IORevPiMIO::FORTE_IORevPiMIO(const forte::StringId paInstanceNameId, CFBContainer &paContainer) :
      ::forte::io::IOConfigFBMultiSlave(scmSlaveConfigurationIO,
                                        scmSlaveConfigurationIONum,
                                        cModuleType,
                                        paContainer,
                                        cFBInterfaceSpec,
                                        paInstanceNameId),
      conn_MAPO(*this, 0),
      conn_IND(*this, 1),
      conn_QI(nullptr),
      conn_DigitalInput_1(nullptr),
      conn_DigitalInput_2(nullptr),
      conn_DigitalInput_3(nullptr),
      conn_DigitalInput_4(nullptr),
      conn_DutyCycle_PulseLength_1(nullptr),
      conn_DutyCycle_PulseLength_2(nullptr),
      conn_DutyCycle_PulseLength_3(nullptr),
      conn_DutyCycle_PulseLength_4(nullptr),
      conn_Fpwm_PulseCount_1(nullptr),
      conn_Fpwm_PulseCount_2(nullptr),
      conn_Fpwm_PulseCount_3(nullptr),
      conn_Fpwm_PulseCount_4(nullptr),
      conn_AnalogInputLogicLevel_1(nullptr),
      conn_AnalogInputLogicLevel_2(nullptr),
      conn_AnalogInputLogicLevel_3(nullptr),
      conn_AnalogInputLogicLevel_4(nullptr),
      conn_AnalogInputLogicLevel_5(nullptr),
      conn_AnalogInputLogicLevel_6(nullptr),
      conn_AnalogInputLogicLevel_7(nullptr),
      conn_AnalogInputLogicLevel_8(nullptr),
      conn_AnalogInput_1(nullptr),
      conn_AnalogInput_2(nullptr),
      conn_AnalogInput_3(nullptr),
      conn_AnalogInput_4(nullptr),
      conn_AnalogInput_5(nullptr),
      conn_AnalogInput_6(nullptr),
      conn_AnalogInput_7(nullptr),
      conn_AnalogInput_8(nullptr),
      conn_DigitalOutput_1(nullptr),
      conn_DigitalOutput_2(nullptr),
      conn_DigitalOutput_3(nullptr),
      conn_DigitalOutput_4(nullptr),
      conn_PwmDutycycle_1(nullptr),
      conn_PwmDutycycle_2(nullptr),
      conn_PwmDutycycle_3(nullptr),
      conn_PwmDutycycle_4(nullptr),
      conn_AnalogOutputLogicLevel_1(nullptr),
      conn_AnalogOutputLogicLevel_2(nullptr),
      conn_AnalogOutputLogicLevel_3(nullptr),
      conn_AnalogOutputLogicLevel_4(nullptr),
      conn_AnalogOutputLogicLevel_5(nullptr),
      conn_AnalogOutputLogicLevel_6(nullptr),
      conn_AnalogOutputLogicLevel_7(nullptr),
      conn_AnalogOutputLogicLevel_8(nullptr),
      conn_AnalogOutput_1(nullptr),
      conn_AnalogOutput_2(nullptr),
      conn_AnalogOutput_3(nullptr),
      conn_AnalogOutput_4(nullptr),
      conn_AnalogOutput_5(nullptr),
      conn_AnalogOutput_6(nullptr),
      conn_AnalogOutput_7(nullptr),
      conn_AnalogOutput_8(nullptr),
      conn_QO(*this, 0, var_QO),
      conn_STATUS(*this, 1, var_STATUS),
      var_BusAdapterOut("BusAdapterOut"_STRID, *this, 0),
      var_BusAdapterIn("BusAdapterIn"_STRID, *this, 1) {};

  void FORTE_IORevPiMIO::setInitialValues() {
    var_QI = 0_BOOL;
    var_DigitalInput_1 = ""_STRING;
    var_DigitalInput_2 = ""_STRING;
    var_DigitalInput_3 = ""_STRING;
    var_DigitalInput_4 = ""_STRING;
    var_DutyCycle_PulseLength_1 = ""_STRING;
    var_DutyCycle_PulseLength_2 = ""_STRING;
    var_DutyCycle_PulseLength_3 = ""_STRING;
    var_DutyCycle_PulseLength_4 = ""_STRING;
    var_Fpwm_PulseCount_1 = ""_STRING;
    var_Fpwm_PulseCount_2 = ""_STRING;
    var_Fpwm_PulseCount_3 = ""_STRING;
    var_Fpwm_PulseCount_4 = ""_STRING;
    var_AnalogInputLogicLevel_1 = ""_STRING;
    var_AnalogInputLogicLevel_2 = ""_STRING;
    var_AnalogInputLogicLevel_3 = ""_STRING;
    var_AnalogInputLogicLevel_4 = ""_STRING;
    var_AnalogInputLogicLevel_5 = ""_STRING;
    var_AnalogInputLogicLevel_6 = ""_STRING;
    var_AnalogInputLogicLevel_7 = ""_STRING;
    var_AnalogInputLogicLevel_8 = ""_STRING;
    var_AnalogInput_1 = ""_STRING;
    var_AnalogInput_2 = ""_STRING;
    var_AnalogInput_3 = ""_STRING;
    var_AnalogInput_4 = ""_STRING;
    var_AnalogInput_5 = ""_STRING;
    var_AnalogInput_6 = ""_STRING;
    var_AnalogInput_7 = ""_STRING;
    var_AnalogInput_8 = ""_STRING;
    var_DigitalOutput_1 = ""_STRING;
    var_DigitalOutput_2 = ""_STRING;
    var_DigitalOutput_3 = ""_STRING;
    var_DigitalOutput_4 = ""_STRING;
    var_PwmDutycycle_1 = ""_STRING;
    var_PwmDutycycle_2 = ""_STRING;
    var_PwmDutycycle_3 = ""_STRING;
    var_PwmDutycycle_4 = ""_STRING;
    var_AnalogOutputLogicLevel_1 = ""_STRING;
    var_AnalogOutputLogicLevel_2 = ""_STRING;
    var_AnalogOutputLogicLevel_3 = ""_STRING;
    var_AnalogOutputLogicLevel_4 = ""_STRING;
    var_AnalogOutputLogicLevel_5 = ""_STRING;
    var_AnalogOutputLogicLevel_6 = ""_STRING;
    var_AnalogOutputLogicLevel_7 = ""_STRING;
    var_AnalogOutputLogicLevel_8 = ""_STRING;
    var_AnalogOutput_1 = ""_STRING;
    var_AnalogOutput_2 = ""_STRING;
    var_AnalogOutput_3 = ""_STRING;
    var_AnalogOutput_4 = ""_STRING;
    var_AnalogOutput_5 = ""_STRING;
    var_AnalogOutput_6 = ""_STRING;
    var_AnalogOutput_7 = ""_STRING;
    var_AnalogOutput_8 = ""_STRING;
    var_QO = 0_BOOL;
    var_STATUS = u""_WSTRING;
  }

  void FORTE_IORevPiMIO::readInputData(const TEventID paEIID) {
    switch (paEIID) {
      case scmEventMAPID: {
        readData(0, var_QI, conn_QI);
        readData(1, var_DigitalInput_1, conn_DigitalInput_1);
        readData(2, var_DigitalInput_2, conn_DigitalInput_2);
        readData(3, var_DigitalInput_3, conn_DigitalInput_3);
        readData(4, var_DigitalInput_4, conn_DigitalInput_4);
        readData(5, var_DutyCycle_PulseLength_1, conn_DutyCycle_PulseLength_1);
        readData(6, var_DutyCycle_PulseLength_2, conn_DutyCycle_PulseLength_2);
        readData(7, var_DutyCycle_PulseLength_3, conn_DutyCycle_PulseLength_3);
        readData(8, var_DutyCycle_PulseLength_4, conn_DutyCycle_PulseLength_4);
        readData(9, var_Fpwm_PulseCount_1, conn_Fpwm_PulseCount_1);
        readData(10, var_Fpwm_PulseCount_2, conn_Fpwm_PulseCount_2);
        readData(11, var_Fpwm_PulseCount_3, conn_Fpwm_PulseCount_3);
        readData(12, var_Fpwm_PulseCount_4, conn_Fpwm_PulseCount_4);
        readData(13, var_AnalogInputLogicLevel_1, conn_AnalogInputLogicLevel_1);
        readData(14, var_AnalogInputLogicLevel_2, conn_AnalogInputLogicLevel_2);
        readData(15, var_AnalogInputLogicLevel_3, conn_AnalogInputLogicLevel_3);
        readData(16, var_AnalogInputLogicLevel_4, conn_AnalogInputLogicLevel_4);
        readData(17, var_AnalogInputLogicLevel_5, conn_AnalogInputLogicLevel_5);
        readData(18, var_AnalogInputLogicLevel_6, conn_AnalogInputLogicLevel_6);
        readData(19, var_AnalogInputLogicLevel_7, conn_AnalogInputLogicLevel_7);
        readData(20, var_AnalogInputLogicLevel_8, conn_AnalogInputLogicLevel_8);
        readData(21, var_AnalogInput_1, conn_AnalogInput_1);
        readData(22, var_AnalogInput_2, conn_AnalogInput_2);
        readData(23, var_AnalogInput_3, conn_AnalogInput_3);
        readData(24, var_AnalogInput_4, conn_AnalogInput_4);
        readData(25, var_AnalogInput_5, conn_AnalogInput_5);
        readData(26, var_AnalogInput_6, conn_AnalogInput_6);
        readData(27, var_AnalogInput_7, conn_AnalogInput_7);
        readData(28, var_AnalogInput_8, conn_AnalogInput_8);
        readData(29, var_DigitalOutput_1, conn_DigitalOutput_1);
        readData(30, var_DigitalOutput_2, conn_DigitalOutput_2);
        readData(31, var_DigitalOutput_3, conn_DigitalOutput_3);
        readData(32, var_DigitalOutput_4, conn_DigitalOutput_4);
        readData(33, var_PwmDutycycle_1, conn_PwmDutycycle_1);
        readData(34, var_PwmDutycycle_2, conn_PwmDutycycle_2);
        readData(35, var_PwmDutycycle_3, conn_PwmDutycycle_3);
        readData(36, var_PwmDutycycle_4, conn_PwmDutycycle_4);
        readData(37, var_AnalogOutputLogicLevel_1, conn_AnalogOutputLogicLevel_1);
        readData(38, var_AnalogOutputLogicLevel_2, conn_AnalogOutputLogicLevel_2);
        readData(39, var_AnalogOutputLogicLevel_3, conn_AnalogOutputLogicLevel_3);
        readData(40, var_AnalogOutputLogicLevel_4, conn_AnalogOutputLogicLevel_4);
        readData(41, var_AnalogOutputLogicLevel_5, conn_AnalogOutputLogicLevel_5);
        readData(42, var_AnalogOutputLogicLevel_6, conn_AnalogOutputLogicLevel_6);
        readData(43, var_AnalogOutputLogicLevel_7, conn_AnalogOutputLogicLevel_7);
        readData(44, var_AnalogOutputLogicLevel_8, conn_AnalogOutputLogicLevel_8);
        readData(45, var_AnalogOutput_1, conn_AnalogOutput_1);
        readData(46, var_AnalogOutput_2, conn_AnalogOutput_2);
        readData(47, var_AnalogOutput_3, conn_AnalogOutput_3);
        readData(48, var_AnalogOutput_4, conn_AnalogOutput_4);
        readData(49, var_AnalogOutput_5, conn_AnalogOutput_5);
        readData(50, var_AnalogOutput_6, conn_AnalogOutput_6);
        readData(51, var_AnalogOutput_7, conn_AnalogOutput_7);
        readData(52, var_AnalogOutput_8, conn_AnalogOutput_8);
        break;
      }
      default: break;
    }
  }

  void FORTE_IORevPiMIO::writeOutputData(const TEventID paEIID) {
    switch (paEIID) {
      case scmEventMAPOID: {
        writeData(cFBInterfaceSpec.getNumDIs() + 0, var_QO, conn_QO);
        break;
      }
      case scmEventINDID: {
        writeData(cFBInterfaceSpec.getNumDIs() + 0, var_QO, conn_QO);
        writeData(cFBInterfaceSpec.getNumDIs() + 1, var_STATUS, conn_STATUS);
        break;
      }
      default: break;
    }
  }

  CIEC_ANY *FORTE_IORevPiMIO::getDI(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_QI;
      case 1: return &var_DigitalInput_1;
      case 2: return &var_DigitalInput_2;
      case 3: return &var_DigitalInput_3;
      case 4: return &var_DigitalInput_4;
      case 5: return &var_DutyCycle_PulseLength_1;
      case 6: return &var_DutyCycle_PulseLength_2;
      case 7: return &var_DutyCycle_PulseLength_3;
      case 8: return &var_DutyCycle_PulseLength_4;
      case 9: return &var_Fpwm_PulseCount_1;
      case 10: return &var_Fpwm_PulseCount_2;
      case 11: return &var_Fpwm_PulseCount_3;
      case 12: return &var_Fpwm_PulseCount_4;
      case 13: return &var_AnalogInputLogicLevel_1;
      case 14: return &var_AnalogInputLogicLevel_2;
      case 15: return &var_AnalogInputLogicLevel_3;
      case 16: return &var_AnalogInputLogicLevel_4;
      case 17: return &var_AnalogInputLogicLevel_5;
      case 18: return &var_AnalogInputLogicLevel_6;
      case 19: return &var_AnalogInputLogicLevel_7;
      case 20: return &var_AnalogInputLogicLevel_8;
      case 21: return &var_AnalogInput_1;
      case 22: return &var_AnalogInput_2;
      case 23: return &var_AnalogInput_3;
      case 24: return &var_AnalogInput_4;
      case 25: return &var_AnalogInput_5;
      case 26: return &var_AnalogInput_6;
      case 27: return &var_AnalogInput_7;
      case 28: return &var_AnalogInput_8;
      case 29: return &var_DigitalOutput_1;
      case 30: return &var_DigitalOutput_2;
      case 31: return &var_DigitalOutput_3;
      case 32: return &var_DigitalOutput_4;
      case 33: return &var_PwmDutycycle_1;
      case 34: return &var_PwmDutycycle_2;
      case 35: return &var_PwmDutycycle_3;
      case 36: return &var_PwmDutycycle_4;
      case 37: return &var_AnalogOutputLogicLevel_1;
      case 38: return &var_AnalogOutputLogicLevel_2;
      case 39: return &var_AnalogOutputLogicLevel_3;
      case 40: return &var_AnalogOutputLogicLevel_4;
      case 41: return &var_AnalogOutputLogicLevel_5;
      case 42: return &var_AnalogOutputLogicLevel_6;
      case 43: return &var_AnalogOutputLogicLevel_7;
      case 44: return &var_AnalogOutputLogicLevel_8;
      case 45: return &var_AnalogOutput_1;
      case 46: return &var_AnalogOutput_2;
      case 47: return &var_AnalogOutput_3;
      case 48: return &var_AnalogOutput_4;
      case 49: return &var_AnalogOutput_5;
      case 50: return &var_AnalogOutput_6;
      case 51: return &var_AnalogOutput_7;
      case 52: return &var_AnalogOutput_8;
    }
    return nullptr;
  }

  CIEC_ANY *FORTE_IORevPiMIO::getDO(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_QO;
      case 1: return &var_STATUS;
    }
    return nullptr;
  }

  forte::IPlugPin *FORTE_IORevPiMIO::getPlugPinUnchecked(size_t paIndex) {
    return (paIndex == 0) ? &var_BusAdapterOut : nullptr;
  }

  forte::ISocketPin *FORTE_IORevPiMIO::getSocketPinUnchecked(size_t paIndex) {
    return (paIndex == 0) ? &var_BusAdapterIn : nullptr;
  }

  CEventConnection *FORTE_IORevPiMIO::getEOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_MAPO;
      case 1: return &conn_IND;
    }
    return nullptr;
  }

  CDataConnection **FORTE_IORevPiMIO::getDIConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_QI;
      case 1: return &conn_DigitalInput_1;
      case 2: return &conn_DigitalInput_2;
      case 3: return &conn_DigitalInput_3;
      case 4: return &conn_DigitalInput_4;
      case 5: return &conn_DutyCycle_PulseLength_1;
      case 6: return &conn_DutyCycle_PulseLength_2;
      case 7: return &conn_DutyCycle_PulseLength_3;
      case 8: return &conn_DutyCycle_PulseLength_4;
      case 9: return &conn_Fpwm_PulseCount_1;
      case 10: return &conn_Fpwm_PulseCount_2;
      case 11: return &conn_Fpwm_PulseCount_3;
      case 12: return &conn_Fpwm_PulseCount_4;
      case 13: return &conn_AnalogInputLogicLevel_1;
      case 14: return &conn_AnalogInputLogicLevel_2;
      case 15: return &conn_AnalogInputLogicLevel_3;
      case 16: return &conn_AnalogInputLogicLevel_4;
      case 17: return &conn_AnalogInputLogicLevel_5;
      case 18: return &conn_AnalogInputLogicLevel_6;
      case 19: return &conn_AnalogInputLogicLevel_7;
      case 20: return &conn_AnalogInputLogicLevel_8;
      case 21: return &conn_AnalogInput_1;
      case 22: return &conn_AnalogInput_2;
      case 23: return &conn_AnalogInput_3;
      case 24: return &conn_AnalogInput_4;
      case 25: return &conn_AnalogInput_5;
      case 26: return &conn_AnalogInput_6;
      case 27: return &conn_AnalogInput_7;
      case 28: return &conn_AnalogInput_8;
      case 29: return &conn_DigitalOutput_1;
      case 30: return &conn_DigitalOutput_2;
      case 31: return &conn_DigitalOutput_3;
      case 32: return &conn_DigitalOutput_4;
      case 33: return &conn_PwmDutycycle_1;
      case 34: return &conn_PwmDutycycle_2;
      case 35: return &conn_PwmDutycycle_3;
      case 36: return &conn_PwmDutycycle_4;
      case 37: return &conn_AnalogOutputLogicLevel_1;
      case 38: return &conn_AnalogOutputLogicLevel_2;
      case 39: return &conn_AnalogOutputLogicLevel_3;
      case 40: return &conn_AnalogOutputLogicLevel_4;
      case 41: return &conn_AnalogOutputLogicLevel_5;
      case 42: return &conn_AnalogOutputLogicLevel_6;
      case 43: return &conn_AnalogOutputLogicLevel_7;
      case 44: return &conn_AnalogOutputLogicLevel_8;
      case 45: return &conn_AnalogOutput_1;
      case 46: return &conn_AnalogOutput_2;
      case 47: return &conn_AnalogOutput_3;
      case 48: return &conn_AnalogOutput_4;
      case 49: return &conn_AnalogOutput_5;
      case 50: return &conn_AnalogOutput_6;
      case 51: return &conn_AnalogOutput_7;
      case 52: return &conn_AnalogOutput_8;
    }
    return nullptr;
  }

  CDataConnection *FORTE_IORevPiMIO::getDOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_QO;
      case 1: return &conn_STATUS;
    }
    return nullptr;
  }

  void FORTE_IORevPiMIO::initHandles() {
    // DI index 0 is QI, the channel pins follow in the order of cChannelLayout
    for (size_t i = 0; i < cChannelLayout.size(); i++) {
      const ChannelLayout &layout = cChannelLayout[i];
      RevPiController::HandleDescriptor desc(static_cast<CIEC_STRING *>(getDI(i + 1))->getStorage(),
                                             layout.mDirection,
                                             mIndex,
                                             layout.mType,
                                             layout.mOffset,
                                             layout.mBit);
      initHandle(desc);
    }
  }

} // namespace forte::eclipse4diac::io::revpi
