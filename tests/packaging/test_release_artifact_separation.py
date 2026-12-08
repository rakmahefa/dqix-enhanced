"""Ensure release artifacts cannot be mistaken for each other in the workflows.

UI PNGs must never be mixed into a release archive upload, and since M5 the
source archive — published once per version, not per architecture — must reach
the publish job exactly once, as its own artifact, never inside a per-architecture
upload.
"""

from __future__ import annotations

from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class ReleaseArtifactSeparationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.workflow = (ROOT / ".github/workflows/linux-release.yml").read_text(encoding="utf-8")

    def test_screenshots_use_a_distinct_artifact_outside_release_download_pattern(self) -> None:
        workflow = self.workflow
        release_step = workflow.split("- name: Upload Linux release archive", 1)[1].split(
            "- name: Upload launcher PNG screenshots separately", 1
        )[0]
        screenshot_step = workflow.split("- name: Upload launcher PNG screenshots separately", 1)[1].split(
            "\n  publish:", 1
        )[0]

        self.assertIn("name: dqix-linux-${{ matrix.arch }}", release_step)
        self.assertNotIn("screenshots", release_step)
        self.assertNotIn("*.png", release_step)
        self.assertIn("name: dqix-launcher-screenshots-${{ matrix.arch }}", screenshot_step)
        self.assertIn("path: build/launcher-screenshots/*.png", screenshot_step)
        self.assertIn("pattern: dqix-linux-*", workflow)

    def test_the_source_archive_is_uploaded_once_by_one_leg_only(self) -> None:
        workflow = self.workflow
        source_step = workflow.split("- name: Upload the source archive", 1)[1].split(
            "- name: Upload launcher PNG screenshots separately", 1
        )[0]

        self.assertIn("if: always() && matrix.arch == 'x86_64'", source_step)
        self.assertIn("name: dqix-linux-source", source_step)
        self.assertIn("build/release/DQIX-Enhanced-*-source.tar.gz", source_step)
        self.assertIn("build/release/SHA256SUMS-source.txt", source_step)
        # The source archive must not ride along in a per-architecture upload.
        self.assertNotIn("source.tar.gz", source_step.replace("DQIX-Enhanced-*-source.tar.gz", ""))
        self.assertNotIn("screenshots", source_step)
        self.assertNotIn("*.png", source_step)

        # The per-architecture upload carries only its own product archive.
        release_step = workflow.split("- name: Upload Linux release archive", 1)[1].split(
            "- name: Upload the source archive", 1
        )[0]
        self.assertIn("DQIX-Enhanced-*-Linux-${{ matrix.arch }}.tar.gz", release_step)
        self.assertNotIn("source.tar.gz", release_step)

    def test_the_publish_job_expects_two_products_and_one_source_archive(self) -> None:
        workflow = self.workflow
        publish = workflow.split("\n  publish:", 1)[1]
        self.assertIn("pattern: dqix-linux-*", publish)
        self.assertIn("-eq 3", publish)
        self.assertIn("sha256sum ./*.tar.gz > SHA256SUMS.txt", publish)

    def test_the_matrix_workflow_carries_the_source_archive_too(self) -> None:
        matrix = (ROOT / ".github/workflows/rakmahefa_matrix.yml").read_text(encoding="utf-8")
        self.assertIn("--source-out", matrix)
        self.assertIn("DQIX-Enhanced-*-source.tar.gz", matrix)
        self.assertIn("SHA256SUMS-source.txt", matrix)
        # No bare DQIX-Enhanced-*.tar.gz glob that would double-count archives.
        release_upload = matrix.split("- name: Upload Linux release archive", 1)[1].split(
            "- name: Upload launcher screenshots", 1
        )[0]
        self.assertNotIn("DQIX-Enhanced-*.tar.gz", release_upload)


if __name__ == "__main__":
    unittest.main()
