import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch
import mpc_mod_installer as m
from prepare_autorun import prepare
from test_installer import make_package


class PrepareTest(unittest.TestCase):
    def test_roundtrip_and_refuses_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            source=Path(folder)/"public.zip";target=Path(folder)/"copy.zip"
            source.write_bytes(make_package())
            proof=prepare(source,target)
            self.assertFalse(proof["private"])
            self.assertEqual(m.Package.from_file(source).files,m.Package.from_file(target).files)
            with zipfile.ZipFile(target) as z:
                self.assertEqual(z.read("README_RU.md"),b"doc")
                self.assertIn("autorun/autorun.check",z.namelist())
            before=target.read_bytes()
            with self.assertRaises(m.InstallError): prepare(source,target)
            self.assertEqual(before,target.read_bytes())

    def test_invalid_firmware_never_creates_output(self):
        with tempfile.TemporaryDirectory() as folder:
            source=Path(folder)/"public.zip";target=Path(folder)/"copy.zip"
            source.write_bytes(make_package())
            pkg=m.Package.from_file(source);pkg.legacy_app_sha256=m.LEGACY_APP_SHA256
            with patch.object(m.Package,"from_file",return_value=pkg):
                with self.assertRaises(m.InstallError): prepare(source,target)
                firmware=Path(folder)/"bad.img";firmware.write_bytes(b"not firmware")
                with self.assertRaises(m.InstallError): prepare(source,target,firmware)
            self.assertFalse(target.exists())


if __name__=="__main__": unittest.main()
