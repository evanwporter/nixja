pkgs: {
    example-kati = pkgs.mkKatiDerivation {
        name = "example-kati";
        src = ./kati;

        expected = "Hello from Kati!";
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

    example-hello = pkgs.mkMesonDerivation {
        name = "example-hello";
        src = ./hello;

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

    example-meson-install = pkgs.mkMesonDerivation {
        name = "example-meson-install";
        src = ./meson-install;

        # Installation must use the built executable without rebuilding it.
        preInstall = ''
            printf '\n#error install must not rebuild\n' >> "$nixjaSourceRoot/main.c"
        '';

        doInstallCheck = true;
        installCheckPhase = ''
            runHook preInstallCheck
            "$out/bin/example"
            runHook postInstallCheck
        '';
    };

    example-embed = pkgs.mkMesonDerivation {
        name = "example-embed";
        src = ./embed;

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
        src = ./header;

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
        src = ./multi-source;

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
        src = ./shared-lib;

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
        src = ./run-script;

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

    example-cd-script = pkgs.mkCMakeDerivation {
        name = "example-cd-script";
        src = ./cd-script;

        nativeBuildInputs = [ pkgs.gnused ];

        expected = "Hello cd-script example!";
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

    example-dynamic-deps = pkgs.mkMesonDerivation {
        name = "example-dynamic-deps";
        src = ./dynamic-deps;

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
        src = ./generated-header;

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
        src = ./generated-tool;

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
        src = ./fmt-lib;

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
        src = ./fmt-pch;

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

    example-relative-header = pkgs.mkNinjaDerivation {
        name = "example-relative-header";
        src = ./relative-header;

        configurePhase = ''
            runHook preConfigure
            substituteInPlace build.ninja --replace-fail @SOURCE_ROOT@ "$PWD"
            runHook postConfigure
        '';

        doCheck = true;
        checkPhase = ''
            runHook preCheck
            ./main
            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            runHook postInstall
        '';
    };

    example-command-directory = pkgs.mkNinjaDerivation {
        name = "example-command-directory";
        src = ./command-directory;

        configurePhase = ''
            runHook preConfigure
            mkdir -p nested/working
            runHook postConfigure
        '';

        installPhase = ''
            runHook preInstall
            install -Dm644 result "$out/result"
            runHook postInstall
        '';

        doInstallCheck = true;
        installCheckPhase = ''
            runHook preInstallCheck
            test "$(cat "$out/result")" = ok
            runHook postInstallCheck
        '';
    };

    example-cmake-install = pkgs.mkCMakeDerivation {
        name = "example-cmake-install";
        src = ./cmake-install;

        # If the install phase asks Ninja to rebuild, compilation must fail.
        preInstall = ''
            printf '\n#error install must not rebuild\n' >> "$nixjaSourceRoot/main.cpp"
        '';

        doInstallCheck = true;
        installCheckPhase = ''
            runHook preInstallCheck
            "$out/bin/example"
            runHook postInstallCheck
        '';
    };

    example-phony = pkgs.mkNinjaDerivation {
        name = "example-phony";
        src = ./phony;

        expected = "Hello from Nixja!\n42";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            ./main > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual

            ./tests > actual-tests
            printf '%s\n' 'All tests passed!' > expected-tests
            cmp expected-tests actual-tests

            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm755 main "$out/bin/main"
            install -Dm755 tests "$out/bin/tests"
            runHook postInstall
        '';
    };

    example-static-source = pkgs.mkNinjaDerivation {
        name = "example-static-source";
        src = ./static-source;

        NIXJA_STATIC_FULL_SOURCE = 1;
        ninjaFlags = [ "full.txt" ];

        expected = "declared\nhidden";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            printf '%s\n' "$expected" > expected
            cmp expected full.txt
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm644 full.txt "$out/full.txt"
            runHook postInstall
        '';
    };

    example-static-explicit-inputs = pkgs.mkNinjaDerivation {
        name = "example-static-explicit-inputs";
        src = ./static-source;

        ninjaFlags = [ "explicit.txt" ];

        expected = "declared";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            printf '%s\n' "$expected" > expected
            cmp expected explicit.txt
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm644 explicit.txt "$out/explicit.txt"
            runHook postInstall
        '';
    };

    example-response-file = pkgs.mkNinjaDerivation {
        name = "example-response-file";
        src = ./response-file;

        expected = "Hello from\na response file!";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            printf '%s\n' "$expected" > expected
            cmp expected result.txt
            cmp expected result@file.txt
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm644 result@file.txt "$out/result.txt"
            runHook postInstall
        '';
    };

    example-symlink-alias = pkgs.mkNinjaDerivation {
        name = "example-symlink-alias";
        src = ./symlink-alias;

        expected = "symlink alias preserved";
        doCheck = true;

        checkPhase = ''
            runHook preCheck

            printf '%s\n' "$expected" > expected
            cmp expected result.txt
            echo "Test was successful"

            runHook postCheck
        '';

        installPhase = ''
            runHook preInstall
            install -Dm644 result.txt "$out/result.txt"
            runHook postInstall
        '';
    };
}
