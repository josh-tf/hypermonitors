# Languages

One `.po` file per language, the same ones the other Hyper mods have, besides English: `de`, `es-ES`, `fr`, `it`, `ja`, `ko`, `pl`, `pt-BR`, `ru`, `uk`, `zh-Hans`, `zh-Hant`.

`python3 scripts/localize.py` writes `en.po` from the source, and so does the build. To add another, copy `en.po` to its code, translate each `msgstr` and run it again.
