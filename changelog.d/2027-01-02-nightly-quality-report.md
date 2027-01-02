# Fixed (2027-01-02, the nightly quality report counts the tests again)

- The report left 19 of its numbers empty: passed and skipped tests, coverage and the clang-tidy findings. It looked for
  them in a separate Linux x64 run and started before the nightly lane had written them. Now it waits for that lane and
  reads the same nightly run ([how](../docs/source/ci.md#the-linux-chain)).
