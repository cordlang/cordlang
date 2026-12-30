"""A buildable negative control and the only admissible evidence of detecting it."""
from pathlib import Path


def mutate_first_id(path):
    """Replace exactly one callback in the runner's temporary JSX copy."""
    path = Path(path)
    source = path.read_bytes()
    old, new = b"selectItem(item.id)", b"selectItem(items[0].id)"
    count = source.count(old)
    if count != 1:
        raise ValueError(f"expected one selectItem(item.id) callback, found {count}")
    path.write_bytes(source.replace(old, new, 1))


def is_expected_mutation(result):
    """Fail closed on passes, timeouts, infrastructure errors or ambiguous evidence."""
    if not isinstance(result, dict) or result.get("id", "mutant-react-first-id") != "mutant-react-first-id":
        return False
    return {k: v for k, v in result.items() if k != "id"} == {
        "status": "fail", "stage": "interaction", "reason": "SELECT_SECOND_ID",
        "expected": "row-42", "actual": "row-17",
    }


if __name__ == "__main__":
    import os
    import subprocess
    import tempfile
    import unittest
    from unittest.mock import patch

    import run_list_if_browser as runner

    class TestMutation(unittest.TestCase):
        def test_exact_substitution_preserves_other_bytes_and_original(self):
            with tempfile.TemporaryDirectory() as tmp:
                original, copy = Path(tmp) / "original.jsx", Path(tmp) / "copy.jsx"
                base = b"// Luz \xe2\x98\x80\r\n() => selectItem(item.id)\r\n"
                original.write_bytes(base)
                copy.write_bytes(original.read_bytes())
                mutate_first_id(copy)
                self.assertEqual(copy.read_bytes(), b"// Luz \xe2\x98\x80\r\n() => selectItem(items[0].id)\r\n")
                self.assertEqual(original.read_bytes(), base)

        def test_invalid_cardinality_does_not_write(self):
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / "copy.jsx"
                for count in (0, 2):
                    with self.subTest(count=count):
                        before = b"() => selectItem(item.id)\r\n" * count
                        path.write_bytes(before)
                        with self.assertRaises(ValueError):
                            mutate_first_id(path)
                        self.assertEqual(path.read_bytes(), before)

        def test_classification(self):
            wrong_id = dict(status="fail", stage="interaction", reason="SELECT_SECOND_ID",
                            expected="row-42", actual="row-17")
            self.assertTrue(is_expected_mutation(wrong_id))
            self.assertTrue(is_expected_mutation({**wrong_id, "id": "mutant-react-first-id"}))
            for patch in (dict(status="pass"), dict(status="detected"), dict(stage="build"),
                          dict(actual="none"), dict(actual="Selected: row-17"), dict(actual=None),
                          dict(actual="row-99"), dict(expected="row-17"),
                          dict(reason="NO_STATUS_TRANSITION"), dict(reason="DOM_CONTRACT"),
                          dict(reason="INVALID_STATUS"), dict(reason="PAGE_ERROR"),
                          dict(reason="CONSOLE_ERROR"), dict(detail="conflicting error"),
                          dict(id="manual-react")):
                with self.subTest(patch=patch):
                    self.assertFalse(is_expected_mutation({**wrong_id, **patch}))
            for key in wrong_id:
                self.assertFalse(is_expected_mutation({k: v for k, v in wrong_id.items() if k != key}))
            self.assertFalse(is_expected_mutation(None))

    class TestCandidateProvenance(unittest.TestCase):
        def test_hidden_index_flags_rejected_even_when_status_is_clean(self):
            for flag in ("--assume-unchanged", "--skip-worktree"):
                with self.subTest(flag=flag), tempfile.TemporaryDirectory() as tmp:
                    root = Path(tmp)
                    fixture = root / "fixture.txt"

                    def git(*args):
                        return subprocess.check_output(["git", "-C", root, *args], text=True).strip()

                    git("init", "-q")
                    fixture.write_bytes(b"original\n")
                    git("add", "--", fixture.name)
                    git("-c", "user.name=Test", "-c", "user.email=test@example.invalid",
                        "-c", "commit.gpgSign=false", "commit", "-qm", "fixture")
                    sha = git("rev-parse", "HEAD")
                    with patch.object(runner, "ROOT", root), patch.dict(os.environ, {"GITHUB_SHA": sha}):
                        runner.clean_candidate(sha)
                        git("update-index", flag, "--", fixture.name)
                        for content in (b"original\n", b"modified\n"):
                            with self.subTest(content=content):
                                fixture.write_bytes(content)
                                self.assertEqual(git("status", "--porcelain=v1", "--untracked-files=all"), "")
                                with self.assertRaisesRegex(ValueError, "index must not hide"):
                                    runner.clean_candidate(sha)

    unittest.main()
