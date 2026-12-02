# Microsoft Visual C++ Redistributable (x64)

Tracked installer: `VC_redist.x64.exe`

- Product/file version: `14.44.35211.0`
- File size: `25,635,768` bytes
- SHA-256: `CC0FF0EB1DC3F5188AE6300FAEF32BF5BEEBA4BDD6E8E445A9184072096B713B`
- Git blob SHA-1: `ef26bb5af2aa7d2bc1c3fe15b89ce8ceee2404e2`
- Official Microsoft version-pinned source: https://aka.ms/vs/17/release/14.44.35211/VC_redist.x64.exe

## Verification

A Windows Server 2022 GitHub Actions job verified that:

- `Get-AuthenticodeSignature` reports `Valid`.
- The signer certificate subject contains `CN=Microsoft Corporation`.
- The file version is at least the installer's configured minimum `14.44.35211.0`.
- The SHA-256 matches the value above.

The verification step passed in the complete CI run [46864766760](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/46864766760). In that same run, the Windows x64 Release job compiled the installer and confirmed the expected `EgoGIG_Setup-x64.exe` artifact. The signature, signer, file version, and SHA-256 were all checked from the clean Git checkout.

## Updating the redistributable

Only replace this binary with a package obtained from an official Microsoft URL. Before updating the manifest, verify the Authenticode signature and Microsoft signer on Windows, record the exact file version and SHA-256, and confirm the package meets the project's minimum Windows version. Update the installer minimum-version check and manual validation checklist together when the supported runtime baseline changes.
