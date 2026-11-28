/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - initial tests
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "forte/util/mainparam_utils.h"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace forte::util::test {
  namespace {
    std::vector<std::string> gValues;

    class TestValueOption final
        : public CommandLineParser::OptionImpl<"tv", "test-value", "<value>", "Value option for the parser tests"> {
      public:
        bool parseOption(const std::string_view paArgument) override {
          gValues.emplace_back(paArgument);
          return true;
        }
    };

    [[maybe_unused]] TestValueOption gTestValueOption;

    class CerrCapture {
      public:
        CerrCapture() : mOriginal(std::cerr.rdbuf(mBuffer.rdbuf())) {
        }

        ~CerrCapture() {
          std::cerr.rdbuf(mOriginal);
        }

        CerrCapture(const CerrCapture &) = delete;
        CerrCapture &operator=(const CerrCapture &) = delete;

        std::string text() const {
          return mBuffer.str();
        }

      private:
        std::ostringstream mBuffer;
        std::streambuf *mOriginal;
    };

    std::string parse(std::vector<std::string> paArguments) {
      gValues.clear();
      paArguments.insert(paArguments.begin(), "forte");
      std::vector<char *> argv;
      for (std::string &argument : paArguments) {
        argv.push_back(argument.data());
      }
      return CommandLineParser::parseCommandLineArguments(static_cast<int>(argv.size()), argv.data());
    }
  } // namespace

  BOOST_AUTO_TEST_SUITE(CommandLineParser_test)

  BOOST_AUTO_TEST_CASE(noArgumentsGiveTheDefaultListenAddress) {
    BOOST_TEST(parse({}) == "localhost:61499");
  }

  BOOST_AUTO_TEST_CASE(valueOptionWithSeparateValue) {
    BOOST_TEST(parse({"--test-value", "abc", "-c", "localhost:61600"}) == "localhost:61600");
    BOOST_TEST(gValues == std::vector<std::string>{"abc"});
  }

  BOOST_AUTO_TEST_CASE(valueOptionWithEqualsValue) {
    BOOST_TEST(parse({"-tv=abc"}) == "localhost:61499");
    BOOST_TEST(gValues == std::vector<std::string>{"abc"});
  }

  BOOST_AUTO_TEST_CASE(valueOptionAsLastArgumentIsAnError) {
    const CerrCapture cerrCapture;
    BOOST_TEST(parse({"-c", "localhost:61601", "--test-value"}) == "");
    BOOST_TEST(gValues.empty());
    BOOST_TEST(cerrCapture.text() == "Option --test-value needs an argument <value>\n");
  }

  BOOST_AUTO_TEST_CASE(valueOptionWithEmptyValueIsAnError) {
    BOOST_TEST(parse({"--test-value="}) == "");
    BOOST_TEST(gValues.empty());
  }

  BOOST_AUTO_TEST_CASE(listenAsLastArgumentIsAnError) {
    const CerrCapture cerrCapture;
    BOOST_TEST(parse({"-c"}) == "");
    BOOST_TEST(cerrCapture.text() == "Option -c needs an argument <IP>:<port>\n");
  }

  BOOST_AUTO_TEST_CASE(listenWithEmptyValueStopsParsing) {
    BOOST_TEST(parse({"--listen=", "--test-value", "abc"}) == "");
    BOOST_TEST(gValues.empty());
  }

  BOOST_AUTO_TEST_CASE(unknownOptionIsAnError) {
    BOOST_TEST(parse({"--no-such-option", "x"}) == "");
    BOOST_TEST(parse({"--no-such-option"}) == "");
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::util::test
