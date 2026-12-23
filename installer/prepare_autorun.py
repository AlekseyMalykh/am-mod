"""Prepare a self-contained, locally owned ZIP for copying autorun to an SD.

No card access, network calls or firmware execution. OS 1.4 output contains
the owner's verified Akai application and is a private installation artifact.
"""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import zipfile

import mpc_mod_installer as installer


def prepare(package: Path, output: Path, legacy_app: Path = None) -> dict:
    pkg = installer.Package.from_file(package)
    files = dict(pkg.files)
    if pkg.legacy_app_sha256:
        if installer.LEGACY_APP_NAME not in files:
            if legacy_app is None:
                raise installer.InstallError("OS 1.4: select your local Akai 1.3 updater/image/application once with --legacy-app.")
            files[installer.LEGACY_APP_NAME] = installer.local_legacy_application(legacy_app)
        if installer.sha256(files[installer.LEGACY_APP_NAME]) != installer.LEGACY_APP_SHA256:
            raise installer.InstallError("Invalid embedded Legacy application.")
    private = installer.LEGACY_APP_NAME in files
    proof = dict(version=pkg.revision, host_firmware=pkg.host_firmware,
                 input_sha256=pkg.sha256, private=private,
                 payload_sha256={n: installer.sha256(b) for n, b in files.items()})
    instructions = (
        "AM MOD: copy installation / установка копированием\n\n"
        f"MPC OS: {pkg.host_firmware}; mod: {pkg.revision}\n"
        "Extract this ZIP on your computer. Copy its autorun folder to the SD root.\n"
        "Распакуйте ZIP на компьютере. Скопируйте папку autorun в корень SD.\n"
        "If autorun already exists, back it up separately before replacing it.\n"
        "Если autorun уже существует, сначала сохраните его отдельную копию.\n"
        "For SampleBoot/DSB/other boot menus use their module layout instead;\n"
        "do not overwrite the boot menu with this direct-start autorun.\n"
        "Для SampleBoot/DSB используйте пакет модуля; этот autorun запускает мод напрямую.\n"
        "Safely eject SD, insert in MPC and start. Accept the startup prompt if shown.\n"
        "Безопасно извлеките SD, вставьте в MPC и запустите; подтвердите запуск при запросе.\n"
        "No firmware update or installer is needed on the MPC.\n"
        "Обновление прошивки и установщик для этой карты не нужны.\n"
        + ("\nPRIVATE: includes your verified Akai application. Do not publish this ZIP.\n"
           "Личный пакет с приложением Akai. Не публикуйте этот ZIP.\n" if private else "")
    )
    output.parent.mkdir(parents=True, exist_ok=True)
    # Stage and verify before creating the final output; never overwrite a file.
    with tempfile.TemporaryDirectory(prefix="am-portable-", dir=output.parent) as tmp:
        staged = Path(tmp) / "portable.zip"
        with zipfile.ZipFile(package) as original, zipfile.ZipFile(staged, "w", zipfile.ZIP_DEFLATED) as z:
            for entry in original.infolist():
                if not entry.is_dir() and entry.filename.split("/")[0] != "autorun":
                    z.writestr(entry, original.read(entry))
            for name, data in files.items():
                z.writestr("autorun/" + name, data)
            z.writestr("COPY-TO-SD.txt", instructions)
            z.writestr("portable-verification.json", json.dumps(proof, indent=2) + "\n")
        verified = installer.Package.from_file(staged)
        if verified.files != files:
            raise installer.InstallError("Portable payload verification failed.")
        try:
            with output.open("xb") as destination, staged.open("rb") as source:
                import shutil
                shutil.copyfileobj(source, destination)
        except FileExistsError:
            raise installer.InstallError("Output already exists; choose a new filename.")
    proof["zip_sha256"] = hashlib.sha256(output.read_bytes()).hexdigest()
    return proof


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--legacy-app", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(prepare(args.package, args.output, args.legacy_app), indent=2))
    except installer.InstallError as error:
        parser.exit(2, f"ERROR: {error}\n")
