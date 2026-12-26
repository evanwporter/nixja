{ self, pkgs, ... }:
{
    # example-kati = pkgs.mkKatiDerivation {
    #     name = "example-kati";
    #     src = self.outPath + "/tests/data/kati";
    #
    #     expected = "Hello from Kati!";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         ./main > actual
    #         printf '%s\n' "$expected" > expected
    #         cmp expected actual
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm755 main "$out/bin/main"
    #         runHook postInstall
    #     '';
    # };

    example-hello = pkgs.mkMesonDerivation {
        name = "example-hello";
        src = self.outPath + "/tests/data/hello";

        expected = "Hello dynamic derivations!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-embed = pkgs.mkMesonDerivation {
        name = "example-embed";
        src = self.outPath + "/tests/data/embed";

        expected = "Hello embedded data!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-header = pkgs.mkMesonDerivation {
        name = "example-header";
        src = self.outPath + "/tests/data/header";

        nativeBuildInputs = [ pkgs.pkg-config ];
        buildInputs = [ pkgs.nlohmann_json ];

        expected = "Hello header example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-multi-source = pkgs.mkMesonDerivation {
        name = "example-multi-source";
        src = self.outPath + "/tests/data/multi-source";

        expected = "Hello multi-source example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-shared-lib = pkgs.mkMesonDerivation {
        name = "example-shared-lib";
        src = self.outPath + "/tests/data/shared-lib";

        expected = "Hello shared-lib example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-run-script = pkgs.mkMesonDerivation {
        name = "example-run-script";
        src = self.outPath + "/tests/data/run-script";

        expected = "Hello run-script example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    # example-cd-script = pkgs.mkMesonDerivation {
    #     name = "example-cd-script";
    #     src = self.outPath + "/tests/data/cd-script";
    #
    #     nativeBuildInputs = [ pkgs.gnused ];
    #
    #     expected = "Hello cd-script example!";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         ./main > actual
    #         printf '%s\n' "$expected" > expected
    #         cmp expected actual
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm755 main "$out/bin/main"
    #         runHook postInstall
    #     '';
    # };

    example-dynamic-deps = pkgs.mkMesonDerivation {
        name = "example-dynamic-deps";
        src = self.outPath + "/tests/data/dynamic-deps";

        nativeBuildInputs = [ pkgs.pkg-config ];
        buildInputs = [ pkgs.nlohmann_json ];

        expected = "Hello dynamic-deps example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-generated-header = pkgs.mkMesonDerivation {
        name = "example-generated-header";
        src = self.outPath + "/tests/data/generated-header";

        expected = "Hello generated header example!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-generated-tool = pkgs.mkCMakeDerivation {
        name = "example-generated-tool";
        src = self.outPath + "/tests/data/generated-tool";

        expected = "Hello generated tool!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-fmt-lib = pkgs.mkMesonDerivation {
        name = "example-fmt-lib";
        src = self.outPath + "/tests/data/fmt-lib";

        nativeBuildInputs = [ pkgs.pkg-config ];
        buildInputs = [ pkgs.fmt ];

        expected = "hello world there";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-fmt-pch = pkgs.mkCMakeDerivation {
        name = "example-fmt-pch";
        src = self.outPath + "/tests/data/fmt-pch";

        buildInputs = [ pkgs.fmt ];

        expected = "hello pch world there";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    # example-phony = pkgs.mkNinjaDerivation {
    #     name = "example-phony";
    #     src = self.outPath + "/tests/data/phony";
    #
    #     expected = "Hello from Nixja!\n42";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         ./main > actual
    #         printf '%s\n' "$expected" > expected
    #         cmp expected actual
    #
    #         ./tests > actual-tests
    #         printf '%s\n' 'All tests passed!' > expected-tests
    #         cmp expected-tests actual-tests
    #
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm755 main "$out/bin/main"
    #         install -Dm755 tests "$out/bin/tests"
    #         runHook postInstall
    #     '';
    # };
    #
    # example-static-source = pkgs.mkNinjaDerivation {
    #     name = "example-static-source";
    #     src = self.outPath + "/tests/data/static-source";
    #
    #     NIXJA_STATIC_FULL_SOURCE = 1;
    #     ninjaFlags = [ "full.txt" ];
    #
    #     expected = "declared\nhidden";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         printf '%s\n' "$expected" > expected
    #         cmp expected full.txt
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm644 full.txt "$out/full.txt"
    #         runHook postInstall
    #     '';
    # };

    # example-static-explicit-inputs = pkgs.mkNinjaDerivation {
    #     name = "example-static-explicit-inputs";
    #     src = self.outPath + "/tests/data/static-source";
    #
    #     ninjaFlags = [ "explicit.txt" ];
    #
    #     expected = "declared";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         printf '%s\n' "$expected" > expected
    #         cmp expected explicit.txt
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm644 explicit.txt "$out/explicit.txt"
    #         runHook postInstall
    #     '';
    # };
    #
    # example-response-file = pkgs.mkNinjaDerivation {
    #     name = "example-response-file";
    #     src = self.outPath + "/tests/data/response-file";
    #
    #     expected = "Hello from\na response file!";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         printf '%s\n' "$expected" > expected
    #         cmp expected result.txt
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm644 result.txt "$out/result.txt"
    #         runHook postInstall
    #     '';
    # };
    #
    # example-symlink-alias = pkgs.mkNinjaDerivation {
    #     name = "example-symlink-alias";
    #     src = self.outPath + "/tests/data/symlink-alias";
    #
    #     expected = "symlink alias preserved";
    #     doCheck = true;
    #
    #     checkPhase = ''
    #         runHook preCheck
    #
    #         printf '%s\n' "$expected" > expected
    #         cmp expected result.txt
    #         echo "Test was successful"
    #
    #         runHook postCheck
    #     '';
    #
    #     installPhase = ''
    #         runHook preInstall
    #         install -Dm644 result.txt "$out/result.txt"
    #         runHook postInstall
    #     '';
    # };
}
