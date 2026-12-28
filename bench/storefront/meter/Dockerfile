FROM node:22-bookworm AS compiler
WORKDIR /build
COPY Makefile .
COPY src src
RUN make
FROM node:22-bookworm
ENV PLAYWRIGHT_BROWSERS_PATH=/opt/browsers PATH="/opt/venv/bin:$PATH"
RUN apt-get update && apt-get install -y --no-install-recommends python3-venv \
 && python3 -m venv /opt/venv && pip install playwright==1.51.0 \
 && python -m playwright install --with-deps chromium
RUN chmod -R a+rX /opt/browsers
WORKDIR /opt/judge
COPY seed/dist/react/package*.json ./
RUN npm ci --no-audit --no-fund
COPY seed seed
COPY judge.py check.py ./
COPY --from=compiler /build/cordlang .
ENV HOME=/tmp npm_config_offline=true
USER node
ENTRYPOINT ["python","-B","judge.py"]
