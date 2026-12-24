FROM scratch
ARG VERSION
ARG REPOSITORY
LABEL org.opencontainers.image.title="Satchel/OS"
LABEL org.opencontainers.image.description="Satchel/OS RP2040 firmware output"
LABEL org.opencontainers.image.source="https://github.com/${REPOSITORY}"
LABEL org.opencontainers.image.licenses="GPL-3.0-only"
LABEL org.opencontainers.image.version="${VERSION}"
COPY picocalc/build/PicoOS.uf2 /PicoOS.uf2

COPY LICENSE /licenses/LICENSE
COPY LICENSE-MIT-LEGACY LICENSE-TESSERAGRID-MIT NOTICE-HB.md /licenses/
COPY licenses/ /licenses/
