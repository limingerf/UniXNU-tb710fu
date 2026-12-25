"""Regression tests for staging ShengUfs inside a checkout or Git hook."""

import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch


stage_source = runpy.run_path(
    str(Path(__file__).resolve().parents[1] / 'build-tb710fu-ufs-adapter.py')
)['stage_source']


class AdapterStagingTests(unittest.TestCase):
    def test_nested_checkout_and_hook(self):
        """Both check and apply must operate on the exported tree."""
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp).resolve()
            parent, source = base / 'parent', base / 'source'
            local = subprocess.check_output(['git', 'rev-parse', '--local-env-vars'], text=True).split()
            env = {k: v for k, v in os.environ.items() if k not in local}

            def git(repo, *args):
                return subprocess.check_output(['git', '-c', 'core.autocrlf=false',
                                                '-C', str(repo), *args], env=env, text=True).strip()

            for repo in (parent, source):
                repo.mkdir()
                git(repo, 'init', '-q')
            for repo, data in [(source, b'pinned\n'), (parent, b'untouched\n')]:
                (repo / 'RootCommands.h').write_bytes(data)
                git(repo, 'add', 'RootCommands.h')
            tree = git(source, 'write-tree')
            (source / 'RootCommands.h').write_bytes(b'dirty\n')
            change = base / 'test.patch'
            change.write_bytes(b'--- a/RootCommands.h\n+++ b/RootCommands.h\n'
                               b'@@ -1 +1 @@\n-pinned\n+applied\n')
            with patch.dict(stage_source.__globals__, PIN=tree):
                for hook in (False, True):
                    overrides = env.copy()
                    if hook:
                        overrides.update(GIT_DIR=str(parent / '.git'), GIT_WORK_TREE=str(parent),
                                         GIT_INDEX_FILE=str(parent / '.git' / 'index'))
                    with self.subTest(hook=hook), patch.dict(os.environ, overrides, clear=True):
                        dest = parent / 'nested' / str(hook)
                        stage_source(source, dest, (change,))
                        self.assertEqual((dest / 'RootCommands.h').read_bytes(), b'applied\n')
                        with self.assertRaisesRegex(ValueError, 'not empty'):
                            stage_source(source, dest, (change,))
                        self.assertEqual((source / 'RootCommands.h').read_bytes(), b'dirty\n')
                        self.assertEqual((parent / 'RootCommands.h').read_bytes(), b'untouched\n')
                        self.assertEqual(git(parent, 'show', ':RootCommands.h'), 'untouched')


if __name__ == '__main__':
    unittest.main()
