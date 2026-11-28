# Third-party notices

The color tables, LUT parser and color settings under `third_party/veyra`
derive from Veyra Live. The OBS effect and CPU reference renderer adapt the
same color math. The original GPL-3.0 license is in
`third_party/veyra/LICENSE`. The baseline is Veyra Live commit
`a4a72e20974069970384ebb7164e25b0601d2ab1` with working-copy changes frozen
on October 20, 2026. This plugin adapts the LUT loader and color-wheel controls,
and implements its own OBS integration and Qt Widgets panel.

OBS Studio and Qt are build and runtime dependencies. Their distributions
provide their own license notices. The installer was built with Inno Setup.
Its Simplified Chinese translation is from kira-96 and uses the MIT license.
The license and pinned source revision are in `installer/languages`.
