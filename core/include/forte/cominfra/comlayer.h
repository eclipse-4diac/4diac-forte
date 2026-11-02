/*******************************************************************************
 * Copyright (c) 2010-2014 fortiss, TU Wien ACIN, Profactor GmbH, MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *    Alois Zoitl - initial implementation and rework communication infrastructure
 *    Michael Hofmann - rework communication infrastructure
 *    Ingo Hegny - fix doxygen-documentation inconsistencies
 *    Martin Melik-Merkumians - add serial communication layer for ONE input and ONE output
 *    Tim Grocki - add flush() for dropping partially received data
 *******************************************************************************/
#ifndef _COMLAYER_H_
#define _COMLAYER_H_

#include "forte/cominfra/comtypes.h"
#include "forte/cominfra/comCallback.h"
#include "forte/util/extevhandlerhelper.h"

namespace forte::com_infra {

  class CBaseCommFB;

  class CComLayer : public CComCallback {
    public:
      ~CComLayer() override;

      /*!\brief Configure the current layer and perform necessary means to setup the connection
       *
       * Depending on the layers functionality different things have to be performed here.
       * This can range from doing nothing to establishing a TCP session.
       *
       * @param paLayerParameter configuration data for this layer
       * @return status of the opening process
       *      - e_InitOk of the opening process was successful
       */
      virtual EComResponse openConnection(char *paLayerParameter) = 0;

      /*!\brief Close this layer
       *
       * Implementations of this function should perform the actions necessary for closing.
       */
      virtual void closeConnection() = 0;

      /*!\brief Take the given data and perform the necessary process for sending
       *
       * If necessary invoke bottom layer sendData functions.
       *
       * @param paData pointer to the data to be sent
       * @param paSize size of the data to be sent
       * @return status of the sending process:
       *    - e_ProcessDataOk ... if sending process was successful
       */
      virtual EComResponse sendData(void *paData, unsigned int paSize) = 0;

      /*!\brief Finish to process the data received in a context outside the communication interrupt i.e. within the
       * event chain of the ComFB.
       *
       * This function shall be used for finishing the data reception.
       */
      virtual EComResponse processInterrupt();

      /*!\brief Drop partially received data
       *
       * The layer that holds the connection calls this on itself when the connection to the peer is gone, so that data
       * of a later connection does not continue an incomplete message of the previous one. The connection itself is not
       * changed. The default implementation forwards the call to the top layer; overrides drop their own partial data
       * and call CComLayer::flush() to keep forwarding it.
       */
      virtual void flush();

      /*!\brief get the top layer
       */
      CComLayer *getTopLayer() const {
        return mTopLayer;
      }

      /*!\brief get the bottom layer
       */
      CComLayer *getBottomLayer() const {
        return mBottomLayer;
      }

      /*!\brief set the bottom layer
       */
      void setBottomLayer(CComLayer *layer) {
        mBottomLayer = layer;
      }

      /*!\brief get the FB of this layer
       */
      CBaseCommFB *getCommFB() const override {
        return mFb;
      }

    protected:
      CComLayer(CComLayer *paUpperLayer, CBaseCommFB *paComFB);

      template<typename T>
      T &getExtEvHandler() {
        return util::getExtEvHandler<T>(*mFb);
      }

      const CIEC_ANY &getSDx(void *paData, int paSdNum);

      EComConnectionState mConnectionState;

      CComLayer *mTopLayer;
      CComLayer *mBottomLayer;
      CBaseCommFB *mFb;

    private:
  };

} // namespace forte::com_infra

#endif
