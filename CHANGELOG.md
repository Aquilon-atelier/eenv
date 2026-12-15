# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog
and this project adheres to Semantic Versioning.

## [Unreleased]

### Added

- Optional `eenv/env_file.hpp`: `from_env<T>(eenv::EnvFile{path})` reads from a
  file the variables absent from the environment.

### Security

- Conversion errors for `Secret<T>` fields no longer include the rejected value.
  The error names the field and the expected type only.

## [1.0.0] - 2026-08-01

### Added

- Initial stable release.
- C++26 static reflection.
- Type-safe environment variable mapping.
- Validation annotations.
- Built-in converters. 
- Comprehensive test suite.
- Stress tests.
- Documentation.
- Examples.

