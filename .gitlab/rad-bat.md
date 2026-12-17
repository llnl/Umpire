# Maintaining host-configs with `rad-bat`

A maintained Umpire build-and-test job defines `RAD_BAT_HOST_CONFIG_NAME`.
When a job also provides the recipe for a Spack refresh, it uses
`RAD_BAT_STACK` and `RAD_BAT_SPEC`; a host-config maintained independently may
be selected by name alone. With `RAD_BAT_MODE` unset, `rad-bat` selects
host-config mode. A missing file is an error and never causes an implicit Spack
invocation.

> **Note:** `rad-bat` also accepts the native RSC spellings
> `RADIUSS_SPACK_STACK` and `RADIUSS_SPACK_SPEC`, which are useful when
> alternating between rad-bat and direct RSC use.

A job with only `RAD_BAT_SPEC` selects Spack mode. A job with only a host-config name
selects host-config mode. If both are present, host-config mode wins unless an
explicit `RAD_BAT_MODE` overrides the selection. Each job logs the set/unset
inputs and selected mode without printing their values.

To regenerate the complete maintained set, start a GitLab pipeline for the
mirrored GitHub branch with:

- `RAD_BAT_MODE=spack`
- optionally `RAD_BAT_PUSH_TO_BUILDCACHE=true` to publish dependencies

Every job creates an immutable, project-specific dependency installation and
publishes its generated host-config as a job artifact. Download all artifacts
into `host-configs/`, review them, and commit them through the normal GitHub
branch and pull-request workflow. The GitLab mirror is never modified by the
refresh pipeline.

Generated host-configs contain readable provenance fields for the expanded
spec, stack, RSC, Spack, package repositories, installation, and originating
CI job. Umpire currently sets `RAD_BAT_PROVENANCE_POLICY=warn`, which reports
differences from the current declarative inputs without failing the job;
`error` makes them blocking and `off` disables the comparison. This check does
not invoke Spack and cannot detect moving references or changes in external
installations.
