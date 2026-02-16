# Contributing

Thanks for contributing.

## Rules

- Keep changes small and reviewable.
- Separate mechanical formatting from functional changes.
- Avoid out-of-scope modifications.
- Preserve `USER CODE` blocks in CubeMX-generated files.
- Do not change global environment paths unless required.
- Do not change/remove license headers in files under `Drivers/`.
- Do not move code from `Drivers/` into authored areas without preserving original license terms.
- If you add third-party middleware/libraries, update `THIRD_PARTY_LICENSES.md`.

## Recommended workflow

1. Configure and build locally.
2. Validate `Debug` build.
3. If applicable, validate ST-LINK flash/debug.
4. Verify third-party files keep required license notices.
5. Update documentation when workflow changes.

## Commit convention

- `feat(<area>): short description`
- `fix(<area>): short description`
- `refactor(<area>): short description`
- `docs: short description`

Examples:

- `feat(blink): add led1-led3 scan effect`
- `fix(vscode): correct stlink gdbserver path`
