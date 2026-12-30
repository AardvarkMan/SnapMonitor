"""Keep the builder's local directories out of distributable firmware."""
Import("env")

for directory, alias in (
    ("$PROJECT_DIR", "snapmonitor"),
    ("$PROJECT_LIBDEPS_DIR", "libdeps"),
    ("$PROJECT_PACKAGES_DIR", "packages"),
):
    path = env.subst(directory)
    for variant in {path.replace("\\", "/"), path.replace("/", "\\")}:
        env.Append(CCFLAGS=[
            "-fmacro-prefix-map=%s=%s" % (variant, alias),
            "-fdebug-prefix-map=%s=%s" % (variant, alias),
        ])
