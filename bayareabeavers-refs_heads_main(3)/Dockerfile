### Build/test container ###
# Define builder stage. It starts from the base image we built, which
# contains all the development tools AND the static (.a) boost libraries.
FROM bayareabeavers:base AS builder

COPY . /usr/src/project
WORKDIR /usr/src/project/build

RUN cmake ..
RUN make
RUN ctest --output-on-failure


### Deploy container ###
# Define deploy stage. It starts from a completely fresh, minimal Ubuntu image.
FROM ubuntu:noble AS deploy

# Install runtime dependencies for Boost (log, regex, etc., in case not fully static)
RUN apt-get update && apt-get install -y \
    libboost-system1.83.0 \
    libboost-thread1.83.0 \
    libboost-log1.83.0 \
    libboost-regex1.83.0 \
    libcurl4 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# COPY the server output binary to "."
COPY --from=builder /usr/src/project/build/bin/webserver .

# COPY the config file
COPY --from=builder /usr/src/project/configs/ /app/configs/

# COPY static file directories (adjust if your dir names differ)
COPY --from=builder /usr/src/project/files /tmp/static_files

# Expose the port from the config (80)
EXPOSE 80

# ENTRYPOINT specifies the binary name.
ENTRYPOINT ["./webserver"]

# CMD specifies the config file argument.
CMD ["./configs/server.config"]
