"""Golden tests for the command-line diagnostics; no Nix daemon required."""

import os
import re
import subprocess
from pathlib import Path

import pytest

GOLDEN = Path(__file__).resolve().parent / "golden"


@pytest.fixture
def run_case(tmp_path, bin_dir, update):
    def run(name, tool, args, files=None, env=None):
        work = tmp_path

        for filename, contents in (files or {}).items():
            path = work / filename
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(contents)

        environment = os.environ.copy()
        environment.update(
            {
                "NO_COLOR": "1",
                "TERM": "dumb",
                "LC_ALL": "C",
            }
        )

        environment.pop("NIX_BUILD_TOP", None)
        environment.pop("out", None)
        environment.pop("PYTEST_CURRENT_TEST", None)

        if env:
            environment.update(env)

        result = subprocess.run(
            [str(bin_dir / tool / tool), *args],
            cwd=work,
            env=environment,
            capture_output=True,
            text=True,
            timeout=20,
        )

        def normalize(output):
            output = re.sub(r"\x1b\[[0-9;]*m", "", output)
            output = output.replace(str(work), "<WORK>")
            output = re.sub(
                r"(?:/[^\s:]+)*/src/(nixja(?:-scan-deps|-task)?/[^\s:]+):\d+:",
                r"<SOURCE>/\1:<LINE>:",
                output,
            )
            return output

        actual = (
            f"exit: {result.returncode}\n"
            f"stdout:\n{normalize(result.stdout)}"
            f"stderr:\n{normalize(result.stderr)}"
        )

        golden = GOLDEN / f"{name}.txt"

        if update:
            golden.parent.mkdir(parents=True, exist_ok=True)
            golden.write_text(actual)
        else:
            assert golden.exists(), f"Missing golden file: {golden}"
            assert golden.read_text() == actual, f"golden: {golden}"

    return run


@pytest.mark.parametrize(
    "name,args",
    [
        pytest.param(
            "nixja_no_args",
            [],
            id="nixja_no_args",
        ),
        pytest.param(
            "nixja_unknown_option",
            ["--bogus"],
            id="nixja_unknown_option",
        ),
        pytest.param(
            "nixja_missing_directory",
            ["-C", "missing", "out"],
            id="nixja_missing_directory",
        ),
    ],
)
def test_nixja_arguments(run_case, name, args):
    run_case(name, "nixja", args)


@pytest.mark.parametrize("tool", ["restat", "clean", "cleandead", "compdb"])
def test_nixja_tools_are_noops(bin_dir, tmp_path, tool):
    result = subprocess.run(
        [str(bin_dir / "nixja" / "nixja"), "-C", str(tmp_path), "-t", tool, "ignored"],
        capture_output=True,
        text=True,
    )
    assert result.returncode == 0
    assert result.stdout == ""
    assert result.stderr == ""


def test_compatibility_tool_does_not_require_build_directory(bin_dir, tmp_path):
    result = subprocess.run(
        [str(bin_dir / "nixja" / "nixja"), "-C", "missing", "-t", "clean"],
        cwd=tmp_path, capture_output=True, text=True,
    )
    assert result.returncode == 0


def test_build_directory_must_be_a_directory(bin_dir, tmp_path):
    (tmp_path / "file").write_text("")
    result = subprocess.run(
        [str(bin_dir / "nixja" / "nixja"), "-C", "file", "-t", "drv"],
        cwd=tmp_path, capture_output=True, text=True,
    )
    assert result.returncode == 1
    assert "not a directory" in result.stderr


def test_build_directory_must_be_within_source_root(bin_dir, tmp_path):
    source = tmp_path / "source"
    source.mkdir()
    result = subprocess.run(
        [str(bin_dir / "nixja" / "nixja"), "-C", "..", "-t", "drv"],
        cwd=source, capture_output=True, text=True,
    )
    assert result.returncode == 1
    assert "Build directory must be inside the source root" in result.stderr


def test_build_directory_symlink_must_stay_inside_source_root(bin_dir, tmp_path):
    source = tmp_path / "source"
    source.mkdir()
    (source / "outside").symlink_to(tmp_path, target_is_directory=True)
    result = subprocess.run(
        [str(bin_dir / "nixja" / "nixja"), "-C", "outside", "-t", "drv"],
        cwd=source, capture_output=True, text=True,
    )
    assert result.returncode == 1
    assert "Build directory must be inside the source root" in result.stderr


@pytest.mark.parametrize(
    "name,manifest",
    [
        pytest.param(
            "manifest_missing",
            None,
            id="manifest_missing",
        ),
        pytest.param(
            "manifest_syntax",
            "not ninja syntax\n",
            id="manifest_syntax",
        ),
        pytest.param(
            "manifest_unknown_rule",
            "build out: missing input\n",
            id="manifest_unknown_rule",
        ),
        pytest.param(
            "manifest_large_syntax",
            "".join(f"build n{i}: phony\n" for i in range(10000)) + "invalid syntax\n",
            id="manifest_large_syntax",
        ),
    ],
)
def test_manifest_errors(run_case, name, manifest):
    run_case(
        name,
        "nixja",
        ["out"],
        {} if manifest is None else {"build.ninja": manifest},
    )


@pytest.mark.parametrize(
    "name,args,files",
    [
        pytest.param(
            "scan_no_args",
            [],
            {},
            id="scan_no_args",
        ),
        pytest.param(
            "scan_missing_database",
            ["missing.json"],
            {},
            id="scan_missing_database",
        ),
        pytest.param(
            "scan_invalid_json",
            ["db.json"],
            {"db.json": "{"},
            id="scan_invalid_json",
        ),
        pytest.param(
            "scan_wrong_shape",
            ["db.json"],
            {"db.json": "{}"},
            id="scan_wrong_shape",
        ),
        pytest.param(
            "scan_empty",
            ["db.json"],
            {"db.json": "[]"},
            id="scan_empty",
        ),
    ],
)
def test_scan_errors(run_case, name, args, files):
    run_case(name, "nixja-scan-deps", args, files)


@pytest.mark.parametrize(
    "name,args",
    [
        pytest.param(
            "task_missing_directory",
            ["-C"],
            id="task_missing_directory",
        ),
        pytest.param(
            "task_unknown_option",
            ["--bogus"],
            id="task_unknown_option",
        ),
        pytest.param(
            "task_unexpected_argument",
            ["input"],
            id="task_unexpected_argument",
        ),
        pytest.param(
            "task_missing_environment",
            ["-o", "x", "--", "true"],
            id="task_missing_environment",
        ),
    ],
)
def test_task_errors(run_case, name, args):
    run_case(name, "nixja-task", args)


def test_task_invalid_input(run_case):
    run_case(
        "task_invalid_input",
        "nixja-task",
        ["-i", "invalid", "--", "true"],
        env={"NIX_BUILD_TOP": "/unused"},
    )


@pytest.mark.parametrize(
    "name,manifest",
    [
        pytest.param(
            "cycle_self",
            "build out: phony out\n",
            id="cycle_self",
        ),
        pytest.param(
            "cycle_two_edges",
            "build out: phony a\nbuild a: phony out\n",
            id="cycle_two_edges",
        ),
        pytest.param(
            "cycle_three_edges",
            "build out: phony a\nbuild a: phony b\nbuild b: phony out\n",
            id="cycle_three_edges",
        ),
        pytest.param(
            "cycle_indirect",
            "build out: phony a\n"
            "build a: phony b\n"
            "build b: phony c\n"
            "build c: phony b\n",
            id="cycle_indirect",
        ),
    ],
)
def test_dependency_cycles(run_case, name, manifest):
    run_case(
        name,
        "nixja",
        ["out"],
        {"build.ninja": manifest},
    )


@pytest.mark.parametrize(
    "name,manifest,files",
    [
        pytest.param(
            "missing_source",
            "rule compile\n"
            "  command = clang++ -c $in -o $out\n"
            "build out.o: compile missing.cpp\n",
            {},
            id="missing_source",
        ),
        pytest.param(
            "missing_static_input",
            "rule copy\n  command = cp $in $out\nbuild out: copy missing.txt\n",
            {},
            id="missing_static_input",
        ),
        pytest.param(
            "missing_explicit_dependency",
            "rule compile\n"
            "  command = clang++ -c main.cpp -o $out\n"
            "build out.o: compile main.cpp missing.hpp\n",
            {"main.cpp": "int main() { return 0; }\n"},
            id="missing_explicit_dependency",
        ),
        pytest.param(
            "missing_implicit_dependency",
            "rule compile\n"
            "  command = clang++ -c $in -o $out\n"
            "build out.o: compile main.cpp | missing.hpp\n",
            {"main.cpp": "int main() { return 0; }\n"},
            id="missing_implicit_dependency",
        ),
        pytest.param(
            "missing_order_only_dependency",
            "rule compile\n"
            "  command = clang++ -c $in -o $out\n"
            "build out.o: compile main.cpp || missing.hpp\n",
            {"main.cpp": "int main() { return 0; }\n"},
            id="missing_order_only_dependency",
        ),
        pytest.param(
            "missing_transitive_dependency",
            "rule copy\n"
            "  command = cp $in $out\n"
            "build intermediate: copy missing.txt\n"
            "build out: copy intermediate\n",
            {},
            id="missing_transitive_dependency",
        ),
        pytest.param(
            "missing_phony_dependency",
            "rule copy\n"
            "  command = cp $in $out\n"
            "build deps: phony missing.txt\n"
            "build out: copy input.txt || deps\n",
            {"input.txt": "hello\n"},
            id="missing_phony_dependency",
        ),
        pytest.param(
            "missing_nested_source",
            "rule compile\n"
            "  command = clang++ -c $in -o $out\n"
            "build out.o: compile src/main.cpp\n",
            {},
            id="missing_nested_source",
        ),
        pytest.param(
            "missing_link_dependency",
            "rule link\n  command = clang++ $in -o $out\nbuild out: link missing.o\n",
            {},
            id="missing_link_dependency",
        ),
    ],
)
def test_missing_dependencies(run_case, name, manifest, files):
    run_case(
        name,
        "nixja",
        ["out.o" if "build out.o:" in manifest else "out"],
        {"build.ninja": manifest, **files},
    )


def test_task_arguments_file(bin_dir, tmp_path):
    import json

    args = ["-i", "-o", "-C", ".", "--exec-only", "--", "printf '%s' 'hello world' > result"]
    args_file = tmp_path / "arguments.json"
    args_file.write_text(json.dumps(args))
    env = os.environ.copy()
    env["NIX_BUILD_TOP"] = str(tmp_path)
    result = subprocess.run(
        [str(bin_dir / "nixja-task" / "nixja-task"), "--args-file", str(args_file)],
        cwd=tmp_path, env=env, capture_output=True, text=True,
    )
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "result").read_text() == "hello world"


def test_task_invalid_arguments_file(bin_dir, tmp_path):
    args_file = tmp_path / "arguments.json"
    args_file.write_text('{"invalid": true}')
    result = subprocess.run(
        [str(bin_dir / "nixja-task" / "nixja-task"), "--args-file", str(args_file)],
        cwd=tmp_path, capture_output=True, text=True,
    )
    assert result.returncode != 0
    assert "Invalid arguments file:" in result.stderr



def test_task_response_file(bin_dir, tmp_path):
    import json

    args_file = tmp_path / "arguments.json"
    args_file.write_text(json.dumps([
        "-i", "-o", "-C", ".", "--exec-only", "--rspfile", "nested/link.rsp",
        "--rspfile-content", "argument with spaces\nsecond line", "--",
        "cat nested/link.rsp > result",
    ]))
    env = os.environ.copy()
    env["NIX_BUILD_TOP"] = str(tmp_path)
    result = subprocess.run(
        [str(bin_dir / "nixja-task" / "nixja-task"), "--args-file", str(args_file)],
        cwd=tmp_path, env=env, capture_output=True, text=True,
    )
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "result").read_text() == "argument with spaces\nsecond line"


def test_task_recreates_command_directory(bin_dir, tmp_path):
    import json

    args_file = tmp_path / "arguments.json"
    args_file.write_text(json.dumps([
        "-i", "--exec-only", "-C", ".", "--directory", "nested/working",
        "--", "cd nested/working && printf ok > ../../result",
    ]))
    env = os.environ.copy()
    env["NIX_BUILD_TOP"] = str(tmp_path)
    result = subprocess.run(
        [str(bin_dir / "nixja-task" / "nixja-task"), "--args-file", str(args_file)],
        cwd=tmp_path, env=env, capture_output=True, text=True,
    )
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "result").read_text() == "ok"
