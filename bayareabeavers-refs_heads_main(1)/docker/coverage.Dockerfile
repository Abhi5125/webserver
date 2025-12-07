### Coverage build container ###

FROM gcr.io/bayareabeavers/bayareabeavers:base AS coverage

WORKDIR /app

# Copy all project files into the container
COPY . .

# Run the coverage build
# The generated HTML coverage report will be available at: build_coverage/report/index.html
RUN mkdir -p build_coverage && cd build_coverage && \
    cmake -DCMAKE_BUILD_TYPE=Coverage .. && \
    make coverage