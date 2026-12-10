# syntax=docker/dockerfile:1.7
#
# Commit image for orx (headless static engine build + libFuzzer harnesses).
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t orx .
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# orx's third-party tree (`extern/`, fetched by upstream's setup.sh and gitignored), pinned to the
# revision upstream's `.extern` names, kept read-only under /opt/toolchains/deps. Headless build only
# needs rpmalloc's header dir, xxHash and LiquidFun (Box2D) from it.
USER root
ARG ORX_EXTERN_REV=af44fee4552f
ARG ORX_EXTERN_SHA256=79e7ee86d6aa7d95959220d469fb2a1f9997307bf94a2ec8f90a91f75955f233
RUN d=/opt/toolchains/deps/orx-extern-${ORX_EXTERN_REV} && mkdir -p "$d" /tmp/orx-extern \
 && curl -fsSL -o /tmp/orx-extern.zip https://codeload.github.com/orx/orx-extern/zip/${ORX_EXTERN_REV} \
 && echo "${ORX_EXTERN_SHA256}  /tmp/orx-extern.zip" | sha256sum -c - \
 && unzip -q /tmp/orx-extern.zip -d /tmp/orx-extern \
 && mv /tmp/orx-extern/orx-extern-${ORX_EXTERN_REV} "$d/src" \
 && rm -rf /tmp/orx-extern /tmp/orx-extern.zip \
 && chmod -R a+rX,go-w "$d"
# LiquidFun 1.1.0 (Box2D) static library, built out of tree from that source with the image's clang
# (uninstrumented dependency, DWARF 3) instead of using the prebuilt .a shipped in extern/.
RUN s=/opt/toolchains/deps/orx-extern-af44fee4552f/src/LiquidFun-1.1.0/src/liquidfun/Box2D \
 && d=/opt/toolchains/deps/liquidfun-1.1.0 && mkdir -p "$d/lib" /tmp/lf-build && ln -s "$s" "$d/src" \
 && ln -s /opt/toolchains/deps/orx-extern-af44fee4552f/src/LiquidFun-1.1.0/include "$d/include" \
 && cd /tmp/lf-build \
 && find "$s/Box2D" -name '*.cpp' | xargs -P"$(nproc)" -I{} sh -c \
      'clang++ -O2 -g -gdwarf-3 -fPIC -I"$0" -c "$1" -o "$(echo "$1" | md5sum | cut -c1-16).o"' "$s" {} \
 && ar rcs "$d/lib/libliquidfun.a" /tmp/lf-build/*.o \
 && cd / && rm -rf /tmp/lf-build && chmod -R a+rX,go-w "$d"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
