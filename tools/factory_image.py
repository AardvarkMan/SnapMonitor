"""`pio run -e t-display-s3 -t factory`: one image to install at address 0x0."""
import hashlib
import os
import subprocess

Import("env")

NAME = "snapmonitor-t-display-s3-factory.bin"


def check(condition, message):
    if not condition:
        raise RuntimeError("Factory image check failed: " + message)


def verify(image, parts, app_offset, esptool):
    """Confirm each input sits at its offset and nothing else was written."""
    offsets = [offset for offset, _ in parts]
    check(offsets == [0x0, 0x8000, 0xE000, app_offset],
          "unexpected layout %s" % offsets)

    covered = bytearray(len(image))
    lengths = {}
    for offset, path in parts:
        with open(path, "rb") as source:
            data = source.read()
        lengths[offset] = len(data)
        written = image[offset:offset + len(data)]
        check(len(written) == len(data), "%s is truncated" % path)
        check(not any(covered[offset:offset + len(data)]), "%s overlaps" % path)
        covered[offset:offset + len(data)] = b"\x01" * len(data)
        # merge_bin may rewrite the bootloader's flash header and digest.
        if offset != 0:
            check(written == data, "%s differs at 0x%x" % (path, offset))
    check(all(used or byte == 0xFF for used, byte in zip(covered, image)),
          "unexpected data between images")

    # ESP32-S3 images (chip id 9); bootloader set to DIO, 16MB at 80MHz.
    for offset in (0, app_offset):
        check(image[offset] == 0xE9 and image[offset + 12] == 9,
              "no ESP32-S3 image at 0x%x" % offset)
    check(image[2] == 0x02 and image[3] == 0x4F, "bootloader flash settings")

    app0 = None
    for entry in range(0x8000, 0x8C00, 32):
        row = image[entry:entry + 32]
        if row[:4] == b"\xaa\x50\x00\x10":
            app0 = (int.from_bytes(row[4:8], "little"),
                    int.from_bytes(row[8:12], "little"))
    check(app0 is not None and app0[0] == app_offset, "app0 partition offset")
    check(len(image) - app_offset <= app0[1], "application exceeds app0")

    for offset in (0, app_offset):
        slice_path = os.path.join(env.subst("$BUILD_DIR"), "factory-slice.bin")
        with open(slice_path, "wb") as target:
            target.write(image[offset:offset + lengths[offset]])
        try:
            report = subprocess.check_output(
                [env.subst("$PYTHONEXE"), esptool, "--chip", "esp32s3",
                 "image_info", "--version", "2", slice_path], text=True)
        finally:
            os.remove(slice_path)
        check("invalid" not in report.lower() and "(valid)" in report,
              "bad checksum or digest at 0x%x" % offset)


def build_factory(target, source, env):
    esptool = os.path.join(
        env.PioPlatform().get_package_dir("tool-esptoolpy"), "esptool.py")
    app_offset = int(env.subst("$ESP32_APP_OFFSET"), 0)
    parts = [(int(offset, 0), env.subst(path))
             for offset, path in env["FLASH_EXTRA_IMAGES"]]
    parts.append((app_offset, env.subst("$BUILD_DIR/${PROGNAME}.bin")))
    parts.sort()

    output_dir = os.path.join(env.subst("$PROJECT_DIR"), "dist")
    os.makedirs(output_dir, exist_ok=True)
    output = os.path.join(output_dir, NAME)
    for stale in (output, output + ".sha256"):
        if os.path.exists(stale):
            os.remove(stale)

    board = env.BoardConfig()
    frequency = board.get("build.f_image", board.get("build.f_flash"))
    command = [
        env.subst("$PYTHONEXE"), esptool, "--chip", "esp32s3", "merge_bin",
        "-o", output,
        "--flash_mode", env.subst("${__get_board_flash_mode(__env__)}"),
        "--flash_freq", "%dm" % (int(frequency.rstrip("L")) // 1000000),
        "--flash_size", board.get("upload.flash_size"),
    ]
    for offset, path in parts:
        command += [hex(offset), path]
    subprocess.check_call(command)

    with open(output, "rb") as merged:
        image = merged.read()
    try:
        verify(image, parts, app_offset, esptool)
    except Exception:
        os.remove(output)
        raise

    digest = hashlib.sha256(image).hexdigest()
    with open(output + ".sha256", "w", newline="\n") as checksum:
        checksum.write("%s  %s\n" % (digest, NAME))
    print("Verified factory image: %s (%d bytes)\nSHA-256 %s"
          % (output, len(image), digest))


env.AddCustomTarget(
    name="factory",
    dependencies="$BUILD_DIR/${PROGNAME}.bin",
    actions=build_factory,
    title="Factory image",
    description="Merge a full-flash image into dist/",
    always_build=True,
)
