# Changelog

All notable changes to XMBflac are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [1.0.0] - 2026-11-28

First release.

### Added

- FLAC files on the Memory Stick show up in *Music → Memory Stick* as
  virtual WAV files, without modifying anything on the Memory Stick.
- FLAC audio is decoded on the fly with dr_flac, with the real duration,
  progress bar, pause and seeking.
- Title, artist, album, year and genre from the FLAC's Vorbis comments are
  shown in the XMB.
- Embedded cover art (preferably the front cover) is shown in the track list
  and while playing, up to 1536×1536, including progressive JPEGs.
- FLAC tracks are labelled with the FLAC codec in the XMB.

[Unreleased]: https://github.com/anxoCastro/XMBflac/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/anxoCastro/XMBflac/releases/tag/v1.0.0
