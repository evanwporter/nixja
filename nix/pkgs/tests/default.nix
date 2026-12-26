# final here is the final package set
{ self, final }:
{
    test-ninja = import ./ninja.nix final;
    test-nix = import ./nix.nix final;
    test-nixja = import ./nixja.nix final;
    test-clang = import ./clang.nix final;
    test-noctalia = import ./noctalia.nix final;

    example-kati = final.mkKatiDerivation {
        name = "example-kati";
        src = self.outPath + "/tests/data/kati";
        target = "main";
    };

    example-hello = final.mkMesonDerivation {
        name = "example-hello";
        src = self.outPath + "/tests/data/hello";

        expected = "Hello dynamic derivations!";
        checkPhase = ''
            runHook preCheck

            "$out/bin/hello" > actual
            printf '%s\n' "$expected" > expected
            cmp expected actual
            touch "$out"
            echo "Test was successful"

            runHook postCheck
        '';
        doCheck = true;
    };

    example-embed = final.mkMesonDerivation {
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

    example-header = final.mkMesonPackage {
        name = "example-header";
        src = self.outPath + "/tests/data/header";
        target = "main";
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.nlohmann_json ];
    };

    example-multi-source = final.mkMesonPackage {
        name = "example-multi-source";
        src = self.outPath + "/tests/data/multi-source";
        target = "main";
    };

    example-shared-lib = final.mkMesonPackage {
        name = "example-shared-lib";
        src = self.outPath + "/tests/data/shared-lib";
        target = "main";
    };

    example-run-script = final.mkMesonPackage {
        name = "example-run-script";
        src = self.outPath + "/tests/data/run-script";
        target = "main";
    };

    example-cd-script = final.mkCMakePackage {
        name = "example-cd-script";
        src = self.outPath + "/tests/data/cd-script";
        target = "main";
        nativeBuildInputs = [ final.gnused ];
        NIXJA_SRC = [ "${final.gnused}" ];
    };

    example-dynamic-deps = final.mkMesonPackage {
        name = "example-dynamic-deps";
        src = self.outPath + "/tests/data/dynamic-deps";
        target = "main";
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.nlohmann_json ];
    };

    example-generated-header = final.mkMesonPackage {
        name = "example-generated-header";
        src = self.outPath + "/tests/data/generated-header";
        target = "main";
    };

    example-generated-tool = final.mkCMakePackage {
        name = "example-generated-tool";
        src = self.outPath + "/tests/data/generated-tool";
        target = "main";
    };

    example-fmt-lib = final.mkMesonPackage {
        name = "example-fmt-lib";
        src = self.outPath + "/tests/data/fmt-lib";
        target = "main";
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.fmt ];
    };

    example-fmt-pch = final.mkCMakePackage {
        name = "example-fmt-pch";
        src = self.outPath + "/tests/data/fmt-pch";
        target = "main";
        buildInputs = [ final.fmt ];
    };

    example-phony = final.mkNinjaPackage {
        name = "example-phony";
        src = self.outPath + "/tests/data/phony";
        target = "all";
    };

    example-static-source = final.mkNinjaPackage {
        name = "example-static-source";
        src = self.outPath + "/tests/data/static-source";
        target = "full.txt";
        NIXJA_STATIC_FULL_SOURCE = 1;
    };

    example-static-explicit-inputs = final.mkNinjaPackage {
        name = "example-static-explicit-inputs";
        src = self.outPath + "/tests/data/static-source";
        target = "explicit.txt";
    };

    example-response-file = final.mkNinjaPackage {
        name = "example-response-file";
        src = self.outPath + "/tests/data/response-file";
        target = "result.txt";
    };

    example-symlink-alias = final.mkNinjaPackage {
        name = "example-symlink-alias";
        src = self.outPath + "/tests/data/symlink-alias";
        target = "result.txt";
    };
}
