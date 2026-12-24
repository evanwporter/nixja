# final here is the final package set
{ self, final }:
{
    test-ninja = import ./ninja.nix final;
    test-nix = import ./nix.nix final;
    test-nixja = import ./nixja.nix final;
    test-clang = import ./clang.nix final;

    example-kati = final.mkKatiDerivation {
        name = "example-kati";
        src = self.outPath + "/tests/data/kati";
        target = "main";
    };

    example-hello = final.mkMesonPackage {
        name = "example-hello";
        src = self.outPath + "/tests/data/hello";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-embed = final.mkMesonPackage {
        name = "example-embed";
        src = self.outPath + "/tests/data/embed";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-header = final.mkMesonPackage {
        name = "example-header";
        src = self.outPath + "/tests/data/header";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.nlohmann_json ];
    };

    example-multi-source = final.mkMesonPackage {
        name = "example-multi-source";
        src = self.outPath + "/tests/data/multi-source";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-shared-lib = final.mkMesonPackage {
        name = "example-shared-lib";
        src = self.outPath + "/tests/data/shared-lib";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-run-script = final.mkMesonPackage {
        name = "example-run-script";
        src = self.outPath + "/tests/data/run-script";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-cd-script = final.mkCMakePackage {
        name = "example-cd-script";
        src = self.outPath + "/tests/data/cd-script";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
        nativeBuildInputs = [ final.gnused ];
        NIXJA_SRC = [ "${final.gnused}" ];
    };

    example-dynamic-deps = final.mkMesonPackage {
        name = "example-dynamic-deps";
        src = self.outPath + "/tests/data/dynamic-deps";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.nlohmann_json ];
    };

    example-generated-header = final.mkMesonPackage {
        name = "example-generated-header";
        src = self.outPath + "/tests/data/generated-header";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-generated-tool = final.mkCMakePackage {
        name = "example-generated-tool";
        src = self.outPath + "/tests/data/generated-tool";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-fmt-lib = final.mkMesonPackage {
        name = "example-fmt-lib";
        src = self.outPath + "/tests/data/fmt-lib";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
        nativeBuildInputs = [ final.pkg-config ];
        buildInputs = [ final.fmt ];
    };

    example-fmt-pch = final.mkCMakePackage {
        name = "example-fmt-pch";
        src = self.outPath + "/tests/data/fmt-pch";
        target = "main";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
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
    };

    example-static-explicit-inputs = final.mkNinjaPackage {
        name = "example-static-explicit-inputs";
        src = self.outPath + "/tests/data/static-source";
        target = "explicit.txt";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-symlink-alias = final.mkNinjaPackage {
        name = "example-symlink-alias";
        src = self.outPath + "/tests/data/symlink-alias";
        target = "result.txt";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 0;
    };

    example-symlink-alias-explicit = final.mkNinjaPackage {
        name = "example-symlink-alias-explicit";
        src = self.outPath + "/tests/data/symlink-alias";
        target = "explicit-result.txt";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };

    example-symlink-compile = final.mkNinjaPackage {
        name = "example-symlink-compile";
        src = self.outPath + "/tests/data/symlink-alias";
        target = "alias.o";
    };

    example-symlink-generated-explicit = final.mkNinjaPackage {
        name = "example-symlink-generated-explicit";
        src = self.outPath + "/tests/data/symlink-alias";
        target = "result.txt";
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    };
}
