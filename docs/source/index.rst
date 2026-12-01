AccelerANTgine documentation
======================================

.. rst-class:: hero-section

Native C++ inference library with C API bindings, Python bindings and CLI tooling, built and
tested on Linux x64, arm64 and riscv64 and on Windows x64 and arm64.

.. grid:: 2
   :gutter: 2

   .. grid-item-card:: Getting Started
      :link: getting_started
      :link-type: doc

      Prerequisites, a release install, presets, the Rust crate, Python bindings, the docs build.

   .. grid-item-card:: API Reference
      :link: api_reference
      :link-type: doc

      The C++ and C API, generated when Doxygen XML is available.

   .. grid-item-card:: Architecture
      :link: graphviz_files
      :link-type: doc

      Include graphs and dependency diagrams.

   .. grid-item-card:: Test Results
      :link: test_results
      :link-type: doc

      CI test result pages and coverage reports.

   .. grid-item-card:: Development Workflow
      :link: development_workflow
      :link-type: doc

      The test suites and lanes, profiling, static analysis.

   .. grid-item-card:: Windows Workflow
      :link: windows_workflow
      :link-type: doc

      Build in the Windows container, then run on the host via PowerShell.

.. toctree::
   :maxdepth: 2
   :caption: Contents:

   overview
   getting_started
   inference_preprocessing
   text_generation
   development_workflow
   windows_workflow
   ci
   engineering_notes
   third_party_licenses
   api_reference
   graphviz_files
   test_results

.. toctree::
   :hidden:

   test-results/index

Indices and tables
==================

* :ref:`genindex`
* :ref:`search`
