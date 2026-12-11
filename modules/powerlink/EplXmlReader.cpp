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
 *   Michael Gafert - changed logging
 *   Franz Höpfinger - migration to tinyxml2
 *******************************************************************************/
#include "EplXmlReader.h"

#include "forte/util/string_utils.h"
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <string.h>
#include <string>
#include "forte/util/devlog.h"
#include "forte/util/string_utils.h"
#include <tinyxml2.h>

using namespace std;

namespace forte::powerlink {

CEplXmlReader::CEplXmlReader(CProcessImageMatrix *paIn, CProcessImageMatrix *paOut) {
  mProcImageIn = paIn;
  mProcImageOut = paOut;
}

CEplXmlReader::~CEplXmlReader() {
}

void CEplXmlReader::setProcessImageIn(CProcessImageMatrix *paIn) {
  mProcImageIn = paIn;
}

void CEplXmlReader::setProcessImageOut(CProcessImageMatrix *paOut) {
  mProcImageOut = paOut;
}

void CEplXmlReader::readXmlFile(const char *paFileName) {
  tinyxml2::XMLDocument xmlDoc;

  if (xmlDoc.LoadFile(paFileName) != tinyxml2::XML_SUCCESS) {
    DEVLOG_ERROR("[powerlink] Could not open file %s: %s\n", paFileName, xmlDoc.ErrorStr());
    return;
  }

  const tinyxml2::XMLElement *appProcess = xmlDoc.FirstChildElement("ApplicationProcess");
  if (appProcess == nullptr) {
    DEVLOG_ERROR("[powerlink] No ApplicationProcess element in %s\n", paFileName);
    return;
  }

  // the output image has to be processed first as the input image refers to its module numbers
  const tinyxml2::XMLElement *processImageIn = nullptr;
  for (const tinyxml2::XMLElement *processImage = appProcess->FirstChildElement("ProcessImage");
       processImage != nullptr; processImage = processImage->NextSiblingElement("ProcessImage")) {
    if (processImage->Attribute("type", "output") != nullptr) {
      createProcImageOut(processImage);
    } else if (processImage->Attribute("type", "input") != nullptr) {
      processImageIn = processImage;
    }
  }
  if (processImageIn != nullptr) {
    createProcImageIn(processImageIn);
  }
}

void CEplXmlReader::createProcImageOut(const tinyxml2::XMLElement *paProcessImage) {
  int currentCnId = -1;
  int currentModuleNr = -1;
  std::string currentModuleId;
  int currentIoNr = -1;

  for (const tinyxml2::XMLElement *channel = paProcessImage->FirstChildElement("Channel"); channel != nullptr;
       channel = channel->NextSiblingElement("Channel")) {
    // Get "Name" attribute
    const char *ioName = channel->Attribute("Name");
    if (ioName == nullptr) {
      DEVLOG_ERROR("[powerlink] Channel without Name attribute ignored\n");
      continue;
    }

    // New IO
    currentIoNr++;

    std::string nameStr(ioName);

    // Get CN ID
    char *pch = strtok(nameStr.data(), ".CN");
    int cnId = forte::util::strtol(pch, 0, 10);

    // Get module ID
    const char *modId = strtok(nullptr, ".");
    if (modId == nullptr) {
      modId = "";
    }

    // Get dataSize
    const char *temp = channel->Attribute("dataSize");
    int dSize = forte::util::strtoul(temp, 0, 10);

    // Get PIOffset
    temp = channel->Attribute("PIOffset");
    long piOffset = forte::util::strtol(temp, nullptr, 16);

    // Get BitOffset
    long bitOffset = 0;
    temp = channel->Attribute("BitOffset");
    if (temp != nullptr) {
      bitOffset = forte::util::strtol(temp, nullptr, 16);
    }

    // Check CN id, module number and add new IO
    if (cnId != currentCnId) { // New CN
      currentCnId = cnId;
      currentModuleNr = 0;
      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListOut.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageOut->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else if (mModuleListOut.moduleNameExist(
                   ioName)) { // IO name exist => this must be a new module with same brand as another
      currentModuleNr++;
      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListOut.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageOut->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else if (currentModuleId == modId) { // same module ID as IO before => must be same module

      mProcImageOut->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else { // new module ID => new module
      currentModuleNr++;
      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListOut.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageOut->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);
    }

    DEVLOG_DEBUG("[powerlink] << %d, %d, %d, %d, %d, %d, %d\n", currentCnId, currentModuleNr, ioName, currentIoNr,
                 dSize, piOffset, bitOffset);
  }
}

void CEplXmlReader::createProcImageIn(const tinyxml2::XMLElement *paProcessImage) {
  int currentCnId = -1;
  int currentModuleNr = -1;
  std::string currentModuleId;
  int currentIoNr = -1;

  for (const tinyxml2::XMLElement *channel = paProcessImage->FirstChildElement("Channel"); channel != nullptr;
       channel = channel->NextSiblingElement("Channel")) {
    // Get "Name" attribute
    const char *ioName = channel->Attribute("Name");
    if (ioName == nullptr) {
      DEVLOG_ERROR("[powerlink] Channel without Name attribute ignored\n");
      continue;
    }

    // New IO
    currentIoNr++;

    std::string nameStr(ioName);

    // Get CN ID
    char *pch = strtok(nameStr.data(), ".CN");
    int cnId = forte::util::strtoul(pch, 0, 10);

    // Get module ID
    const char *modId = strtok(nullptr, ".");
    if (modId == nullptr) {
      modId = "";
    }

    // Get dataSize
    const char *temp = channel->Attribute("dataSize");
    int dSize = forte::util::strtoul(temp, 0, 10);

    // Get PIOffset
    temp = channel->Attribute("PIOffset");
    long piOffset = forte::util::strtol(temp, nullptr, 16);

    // Get BitOffset
    long bitOffset = 0;
    temp = channel->Attribute("BitOffset");
    if (temp != nullptr) {
      bitOffset = forte::util::strtol(temp, nullptr, 16);
    }

    // Check CN id, module number and add new IO
    if (cnId != currentCnId) { // New CN
      currentCnId = cnId;

      currentModuleNr = getModuleNr(ioName);

      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListIn.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageIn->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else if (mModuleListIn.moduleNameExist(
                   ioName)) { // IO name exist => this must be a new module with same brand as another

      currentModuleNr = getModuleNr(ioName);

      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListIn.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageIn->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else if (currentModuleId == modId) { // same module ID as IO before => must be same module

      mProcImageIn->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);

    } else { // new module ID => new module

      currentModuleNr = getModuleNr(ioName);

      currentModuleId = modId;
      currentIoNr = 0;

      mModuleListIn.addEntry(ioName, piOffset, bitOffset, currentModuleNr);
      mProcImageIn->addEntry(cnId, currentModuleNr, currentIoNr, dSize, piOffset, bitOffset);
    }

    DEVLOG_DEBUG("[powerlink] << %d, %d, %d, %d, %d, %d, %d\n", currentCnId, currentModuleNr, ioName, currentIoNr,
                 dSize, piOffset, bitOffset);
  }
}

int CEplXmlReader::getModuleNr(const char *paIoId) {
  // the module is identified by the first two parts of the IO name, e.g., CN1.M01
  std::string localCopy(paIoId);
  const char *cnPart = strtok(localCopy.data(), ".");
  const char *modulePart = strtok(nullptr, ".");
  std::string dest = std::string(cnPart != nullptr ? cnPart : "") + "." + (modulePart != nullptr ? modulePart : "");

  int occurences = mModuleListIn.getNrOfModules(dest.c_str());
  int modNr = mModuleListOut.getModuleNr(dest.c_str(), occurences + 1);
  if (modNr == -1) {
    DEVLOG_ERROR("[powerlink] Could not find module number for %s\n", dest.c_str());
  }

  return modNr;
}

} // namespace forte::powerlink
