# Community application submissions

Copy `.template/` to a new directory named for your app ID, then edit `app.json`, `main.c` and `README.md`. Do not edit or replace files in the template itself.

Build locally from the repository root:

```sh
make -C tools/sdk APP=MYAPP APP_SRC="$PWD/applications/community/my-app/main.c" BUILD_DIR="$PWD/build/community" APP_NAME="My App" bite
```

Submit the complete source directory through a GitHub pull request using the application submission template. A source PR is the community upload path. CI builds a candidate but does not add it to Satchel Depot. Maintainer approval and exact-artifact hardware qualification are required.
