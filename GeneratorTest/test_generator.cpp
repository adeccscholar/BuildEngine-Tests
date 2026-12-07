// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#include <adecc/cpp_core/tests/generator_test.h>
#include <exception>
#include <iostream>

/**
\brief Executes the standalone generator regression tests.
\returns Zero on success, one on failure.
*/
int main() {
   try {
      adecc::tests::RunGeneratorTests();
      std::cout << "Generator tests PASS\n";
      return 0;
      }
   catch(std::exception const& aError) {
      std::cerr << "Generator tests FAIL: " << aError.what() << '\n';
      return 1;
      }
   }
