Test Results
============

The Linux CI chain (``scripts/linux/ci-run-all.sh``, :ref:`linux-build-and-test`) writes both reports:

- One page per JUnit report of the test step, listed below. ``scripts/linux/junit_to_markdown.py``
  renders each ``docs/test_results*.xml`` before Sphinx runs. A build without a report gets a page saying so.
- `Coverage report <../coverage/index.html>`_: the coverage HTML under ``docs/coverage``.

.. toctree::
   :maxdepth: 1
   :glob:

   *
