# Satchel BITE application starter

This is a minimal freestanding C application template for the Satchel/OS public ABI. Replace the placeholder copyright holder and license after choosing the terms for your application.

Build from the repository root:

```sh
python3 tools/satchel.py build MyApp applications/community/MyApp/main.c
python3 tools/satchel.py inspect build/MyApp.bite
```

The resulting `.bite` is a native executable, not a sandboxed program. It has firmware privileges. Test on a scratch card first; do not overwrite a user's existing app. Consult `docs/ABI.md` and `tools/sdk/README.md` before using optional APIs.
