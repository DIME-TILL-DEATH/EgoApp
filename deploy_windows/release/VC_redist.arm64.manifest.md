# Microsoft Visual C++ Redistributable (ARM64)

Tracked installer: `VC_redist.arm64.exe`

- Product/file version: `14.44.35211.0`
- File size: `11,722,336` bytes
- SHA-256: `5139E1440C3A20B92153A4DB561C069A0175AAF76C276C3E5B6F56099EDCF4B0`
- Git blob SHA-1: `be42c53cf546342898923091b3598e54fbe5a438`
- Official Microsoft version-pinned source: https://aka.ms/vs/17/release/14.44.35211/VC_redist.arm64.exe

## Verification

The native Windows 11 ARM64 GitHub Actions job verified that:

- `Get-AuthenticodeSignature` reports `Valid`.
- The signer certificate subject contains `CN=Microsoft Corporation`.
- The exact file version is `14.44.35211.0`, meeting the installer's configured minimum.
- The SHA-256 matches the value above.
- The ARM64 Release installer compiles as `EgoGIG_Setup-arm64.exe` and stages this redistributable in its payload.

These checks passed in [PR CI run 47073792776](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47073792776) and [push CI run 47073784310](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47073784310). The file size and Git blob SHA-1 are taken from the Git tree for the tested commit.

## Updating the redistributable

Only replace this binary with a package obtained from an official Microsoft URL. Before updating the manifest, verify the Authenticode signature and Microsoft signer on native Windows, record the exact file version, SHA-256, file size, and Git blob SHA-1, and confirm the package meets the project's minimum Windows version. Update the installer minimum-version check and manual validation checklist together when the supported runtime baseline changes.
