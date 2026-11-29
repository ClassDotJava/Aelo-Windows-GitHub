# Releases

1. Commit the intended source revision and run the platform build workflow.
2. Test the resulting package: installation, login, inventory, chat, appearance,
   Photo Studio, voice and embedded media.
3. Attach the installer or DMG, its matching source archive, and `SHA256SUMS.txt`
   to the same GitHub release. Identify alpha and preview builds clearly.
4. Add the release asset URL to the corresponding platform download on the
   Aelo website. Windows x64 is for Intel and AMD; the Mac workflow targets
   Apple Silicon and Intel.

Use the artifacts from the successful run for that exact commit. Workflow
artifacts are temporary build outputs; GitHub Releases are the public downloads.
