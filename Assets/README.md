# ACNA DISFIGURE assets

Shared product assets live here so the UI can be rebuilt consistently.

```
Assets/
  Fonts/     optional display faces (the current build uses Segoe UI + the
             system monospaced face so the plugin has no runtime font files)
  Icons/     vector marks and installer artwork
  Shaders/   reserved for the spectral visualiser (GPU path, post 1.0)
  Presets/   factory patches exported as XML for cross-project reuse
```

The DISFIGURE prism mark is drawn procedurally in
`Source/Interface/AcnaTheme.h` (`drawLogo`), so it scales to any editor size
without an image asset. Font binaries are intentionally not committed yet; add
them here and register them in `PluginEditor` when the licence for the required
face is settled.
