# Radio Two 1.24: publishing checklist

The app and FAP have not been modified for this documentation-only package.

## GitHub repository

1. Create a new empty public RadioTwo repository in GitHub Desktop. Do not let Desktop generate a license, README or gitignore because this package already supplies them.
2. Copy the contents of this extracted folder (not the enclosing folder) into the repository. Verify LICENSE, README.md and radio_two/application.fam are at their expected locations.
3. Confirm you hold the rights to distribute the source, music and artwork under GPLv3. Confirm no private information is in the project.
4. Capture a genuine screenshot using qFlipper, save as radio_two/screenshots/ss0.png, and include it in the source commit. Optionally capture further screenshots and update the manifest screenshot list.
5. Test the app on the target device. Keep all prior hardware safety checks. Specifically verify the version, About scrolling, ability to stop transmitting, and hardware fault handling.
6. Commit and publish (or push). Record the public repository URL and full commit SHA.
7. On GitHub, create a release with tag v1.24 at that commit. Attach the matching RadioTwo_1.24.fap. GitHub creates source archives automatically. Mark the release as a pre-release if physical testing is not complete.

## Flipper Apps Catalog

1. Check the latest official contribution guide and manifest specification:
   - https://github.com/flipperdevices/flipper-application-catalog/blob/main/documentation/Contributing.md
   - https://github.com/flipperdevices/flipper-application-catalog/blob/main/documentation/Manifest.md
2. Verify the source builds with uFBT for the latest supported release or release candidate firmware.
3. Fork https://github.com/flipperdevices/flipper-application-catalog and clone your fork in GitHub Desktop.
4. Create a branch for the submission. Copy catalog/manifest.yml.template from the RadioTwo repository to applications/Tools/radio_two/manifest.yml in the catalog fork.
5. Replace both placeholders with the real public RadioTwo origin and full source commit SHA; verify that the source revision includes its screenshot(s).
6. Commit and push the catalog branch. Open a pull request to flipperdevices/flipper-application-catalog and complete its submission template.
7. Disclose the external transmitter and shielded/conducted Full Range bench profile honestly in the submission. Catalog reviewers may require compliance changes. An external hardware profile does not establish lawful operation; never use it to bypass radio restrictions.
8. Wait for review and automated build results. Publishing a GitHub release does not publish the app in the official catalog.

## Status

The source archive includes the catalog metadata, not a fabricated device image or a live GitHub reference. The screenshot, repository URL, source SHA, and catalog approval are still required.
