# Setting up AIPlaysAll on GitHub

How the repository has to be set up for the build, the releases and the AI Assistant to work. The workflow ([`.github/workflows/aiplaysall-windows.yml`](.github/workflows/aiplaysall-windows.yml)) needs no secrets and no token of yours: it uses the `GITHUB_TOKEN` that GitHub gives every run. (One secret is optional: `AIPLAYSALL_SIGNING_KEY`, to sign the updates; see [docs/DEVELOPING.md](docs/DEVELOPING.md#signing-the-updates).) What it needs are the settings below.

Written on 26 November 2026. GitHub moves its settings around; where a name below is not where you find it, the setting is the same one.

## 1. Make the repository

1. **A new, empty repository** (github.com/new): no README, no `.gitignore`, no license; those are in the code. A name such as `AIPlaysAll`. Make it **public**: the build runs on a Windows runner, which is free for a public repository; in a private one the minutes count double against the free ones (a build of about 20 minutes is then 40), and the 10 GB of cache is shared. Check GitHub's current prices before you choose private.
2. **Fork or not.** A fork of `PokemonAutomation/Arduino-Source` keeps the line "forked from" and the page "Compare", and can open pull requests to Pokémon Automation. But an account normally has one fork of the same repository (the old one), and a fork cannot be turned into a plain repository except by GitHub's support. A new repository that is not a fork is clean: it gets the full history by a push, the history credits the authors, and a fix for Pokémon Automation is offered from a fork of theirs (the old one will do). This guide assumes a repository that is not a fork.
3. **The code, with or without its history.** The code is MIT-licensed, Copyright (c) 2021 Alexander J. Yee: the file `LICENSE` stays. There are two ways, and this repository was made the second way:

   - *With the history* (the importer): github.com/new/import, the address of the old repository as the source, then the name. The history (with the authors), all branches and the tags come along; the releases do not. A copy made by `git clone --depth` cannot be pushed this way: GitHub refuses a history that is cut off.
   - *As a snapshot*: one commit with the files as they are, and the history stays in the old repository. [CHANGES.md](CHANGES.md) and [CHANGED-FILES.md](CHANGED-FILES.md) then say what differs from Pokémon Automation.

     ```
     git checkout --orphan snapshot
     git add -A && git commit -m "AIPlaysAll, a snapshot of <old repository> at build <N>"
     git push https://github.com/<owner>/<repo>.git snapshot:main
     ```

   Do not push the branches `claude/...` that exist now; they are finished pull requests of the old repository. Releases do not move with a push: see section 6.
4. **The default branch is `main`** (Settings → General → Default branch). The builds, the pull requests of the AI and the update check all look at it.

## 2. Tell the program where it lives

The program has the address of its repository in one place: `PROJECT_HOME_URL` in [`SerialPrograms/Source/CommonFramework/Globals.cpp`](SerialPrograms/Source/CommonFramework/Globals.cpp), as `https://github.com/<owner>/<repo>/tree/<branch>`. The About window, the button "Check for updates" and the AI Assistant (which repository it reads, and which branch is the base of its pull requests) take their owner, name and branch from it. Change it, and the other places that have the address (links in texts, the bug report, the repairs, the downloads of the Pokémon GO models):

```
git grep -lI 'MajorLOL/AIPlaysAll' -- SerialPrograms/Source README.md SECURITY.md docs .github | xargs sed -i 's#MajorLOL/AIPlaysAll#<owner>/<repo>#g'
```

Check `Globals.cpp` afterwards: `PROJECT_HOME_URL` ends in `/tree/main` and `PROJECT_HOME_TEXT` is `github.com/<owner>/<repo>`. The self-tests have the repository's name in their made-up data as well (`TEST_REPOSITORY` in `Assistant_SelfTest.cpp`, `PROJECT_URL` in `AIPlaysAll_SelfTest.cpp`): change it there too, or the interface test fails, because the AI Assistant does not find its repository in the made-up GitHub.

## 3. Settings of the repository

### Actions (Settings → Actions → General)

| Setting | Value | Why |
|---|---|---|
| Actions permissions | Allow all actions and reusable workflows, **or** "Allow owner, and select non-owner actions" with: `actions/*`, `github/codeql-action@*`, `jurplel/install-qt-action@*`, `hendrikmuhs/ccache-action@*` | The workflows use these four owners' actions, each pinned by its commit. |
| Workflow permissions | **Read repository contents and packages permissions** | The workflow asks for what it needs by itself: `build` reads; `number` (reserves the build number with a tag), `publish` and `unreserve` write (`contents: write`; `publish` also `actions: read`, and `id-token: write`, `attestations: write` and `artifact-metadata: write` for the attestation). The default stays read so that nothing else can write. |
| Allow GitHub Actions to create and approve pull requests | Off | Nothing here needs it. |
| Fork pull request workflows from outside collaborators | **Require approval for all outside collaborators** | A pull request's build runs the code of the pull request, on your runners and your minutes. |
| Artifact and log retention | The default (90 days) or less | The artifact "AIPlaysAll-Windows" is about the size of the program. |

If your account or organization limits what a workflow may write to **read-only, with no way for a job to ask for more**, `publish` cannot make a release: allow it, or the builds are made and tested but not published.

### Branches (Settings → Rules → Rulesets, or Branches → Branch protection)

For `main`:

- Require a pull request before merging (the AI's changes arrive that way, from `claude/...`).
- Require status checks to pass: **`build`** (the job of the workflow "AIPlaysAll - Windows build"; it can be picked only after it has run once). This is what keeps a change that does not compile or does not start from reaching the branch the releases are made from.
- Block force pushes and deletion.
- Do not require an approving review if you are the only one who works on it (you cannot approve your own pull request); add it when there are two of you.

Do not add a rule that stops the workflow from pushing tags: the job `number` makes the tag of the release (`v0.3.23.6`) with its `GITHUB_TOKEN`.

### General (Settings → General)

- Features: Issues on. Wikis, Projects and Discussions off unless you use them. (There is no GitHub Pages site.)
- Pull requests: allow squash merging (a tidy history for the AI's pull requests) and **Automatically delete head branches** (the `claude/...` branches go away after a merge).
- About (the gear at the right of the repository's front page): a description, the topics (20 at most) and no website; those of this repository are on its front page.

### Code security (Settings → Advanced Security, or Code security and analysis)

- **Dependency graph**, **Dependabot alerts** and **Dependabot security updates**: on. [`.github/dependabot.yml`](.github/dependabot.yml) already asks for a monthly update of the actions in the workflows and the Python packages of the tests; because they are pinned by commit, a pull request of Dependabot changes the commit and the comment with the version, and the pull request is built as any other.
- **Secret scanning** and **push protection**: on (free for a public repository). They stop a Claude key or a GitHub token that is pasted into a file from being pushed.
- **Code scanning**: leave GitHub's own "Default setup" **off**. The workflow [`.github/workflows/codeql.yml`](.github/workflows/codeql.yml) does it: Python and the workflows on the pull requests that change them, C++ once a week. The default setup would switch that workflow off and scan C++ as often as the rest. What it finds is under Security > Code scanning.
- **Private vulnerability reporting**: on, and say so in [SECURITY.md](SECURITY.md) ("Reporting" says to open an issue; a security hole should not be reported in the open).

## 4. The token that the AI Assistant uses

The panel needs two things from you, and neither is stored in the repository: your own **Claude API key**, and a **fine-grained personal access token** for this one repository (github.com/settings/personal-access-tokens/new): "Only select repositories" → this repository; permissions **Contents: Read and write** and **Actions: Read-only**; nothing else; an expiry (90 days). The program keeps both encrypted with your Windows account. The full explanation is in [ASSISTANT.md](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md).

The token can write to every branch the repository's rules let it; the rule of section 3 (pull request, status check) is what keeps a change of the AI's off `main` until you merge it. The program itself only commits to branches named `claude/...`.

## 5. The workflows of Pokémon Automation

Pokémon Automation's repository has workflows of its own: `cpp-ci-serial-programs-*` and `cpp-ci-python-bindings.yml` (builds on Windows, Linux and macOS, with tests that need the `CommandLineTests` repository) and `tabs.yml` (no tab characters in source). They run on pushes to **`main`** and on every pull request, which here is the branch of AIPlaysAll itself. So in this repository:

- `tabs.yml` is cheap and useful: it stays.
- The `cpp-ci-*` files are **removed**: each would start 20 to 40 minutes of builds on three systems at every push and pull request, and AIPlaysAll's own workflow already builds and tests all of them. (If a commit taken from Pokémon Automation, section 9, changes one of them, leave that part out.)

## 6. Releases and versions

- Every push to `main` that passes its tests makes a **pre-release** with the tag `v<version>.<day>.<N>`, named "AIPlaysAll - V 0.3.23.6" for example (see the next point), with `AIPlaysAll-Windows.zip`, its SHA-256 in the text and a list of its parts (`AIPlaysAll-Windows.sbom.cdx.json`). The Linux packages are added when their build is done. The pictures of the interface test stay in the run's artifact.
- **The version and the build.** A build is `<version>.<day>.<N>` ([MILESTONES.md](MILESTONES.md)): the version (`0.3`) is the one line of the file [`VERSION.txt`](VERSION.txt), raised by hand when a milestone is reached; the day counts from the first build of that version (Dutch time, 99 at most); N counts the builds of that day and starts at 1. The job "number" refuses a `VERSION.txt` lower than one that has builds. It makes the tag before the build starts, so two builds can never take the same number (a taken tag: it tries the next one), and the job "unreserve" deletes it again when the build is not published. The program shows it as its build ("AIPlaysAll (build 0.3.23.6)") and compares versions by their four numbers.
  Never delete the newest release: the next build would take its number again. (In a repository that was **imported**, the tags come along but not the releases: a build would get a number whose tag exists already, and its release would be tied to the old commit. That is what happened to build 100 of MajorLOL/arduino-source on 26 November 2026, after its release had been deleted.)
- The builds before the versions are numbered: up to 102 in MajorLOL/arduino-source, and 103 and 104 here. They do not count for the version.
- A release made by `publish` is a pre-release on purpose: every build is a **dev build**, and none is "the latest" until you make it a beta or a stable build. The update check of the About window reads the list of releases and says whether a higher version exists in the channel it follows.
- A **beta** is a published build that was tried by hand on a console, and a **stable build** a beta that stood a week without a serious report. The workflow **AIPlaysAll - Beta** ([`.github/workflows/aiplaysall-beta.yml`](.github/workflows/aiplaysall-beta.yml); Actions → Run workflow: the build, empty for the newest, a line on what was tried, and what it becomes: beta, stable or dev) marks a beta as a release instead of a pre-release and puts a section "Beta" with the date and what was tried at the top of its text; a stable build gets "(stable)" in its title, a section "Stable" above "Beta", and GitHub's "latest" (a beta marked while a stable build exists is not made the latest, so the stable build keeps that place and the link `releases/latest`). Nothing is rebuilt: the zip and its SHA-256 stay. Only the macOS version is made then, because a dev build has none: the same run builds it from the commit of the release and adds it about an hour later (a release that has it already keeps it). When GitHub has no Mac free or that build fails, the beta stands without it, and *Re-run failed jobs* on the run tries again. The program's stable channel follows GitHub's latest release (so the newest beta while there is no stable build), its beta channel the betas, and its dev channel every build; a new copy follows the stable builds, a copy that was updated before the stable channel existed stays on the betas, and About changes it. With "dev", the same workflow makes the build a pre-release again. It needs `contents: write`, as `publish` does.
- A pull request's build is named after the pull request (`pr<number>`) and is not published.
- The program is not signed with a certificate, so Windows warns when it starts. The release's text says to compare the SHA-256 first, and each zip has an attestation of GitHub that says which workflow and commit made it ([SECURITY.md](SECURITY.md#checking-a-download)).

## 7. What a build needs from outside

All of it public; none of it needs a secret. The full list of libraries, with versions and licenses, is in [CREDITS.md](CREDITS.md):

| What | Where from | Pinned by |
|---|---|---|
| Resources, firmware and scripts | `PokemonAutomation/Packages` | A commit (in the workflow: "move it on purpose"). The zip has only the list of these files with their hashes; the program downloads them at its first start. |
| Qt 6.12.1 | `jurplel/install-qt-action`, with `aqtinstall` | The commit of both. |
| esptool | Espressif's release | Its version and SHA-256. |
| mGBA, libdatachannel and Mbed TLS | Their repositories on GitHub | A tag. |
| The screen models for Pokémon GO | [RegiBot](https://github.com/Juancavr6/RegiBot), by the workflow `aiplaysall-go-models.yml` | The SHA-256 of each file. |
| Pictures for the tests | `PokemonAutomation/CommandLineTests` and the repositories the workflow names | A commit. |
| ccache | Its release | Its version. |
| The compiler's cache | The repository's Actions cache (`aiplaysall-windows-2025`, 5 GB) | Written by pushes, read by pull requests. |

The first build in a new repository has an empty cache and takes about 35 minutes to compile; after that, 2 to 15. With the tests, a run takes about an hour. The Actions cache of a repository is 10 GB in total and old entries are removed by GitHub after 7 days without use: a pause of more than a week means a slow build again.

## 8. The first run, as a list

1. Push `main` (section 1). The workflow starts by itself.
2. Open Actions → "AIPlaysAll - Windows build". The step "Build" and every test step after it ("Interface test" to "Crash test", "Mobile test" and "Pokemon Automation's tests") must be green; "Summary of the tests" lists them. In the log of the setup test and the interface test, the pictures are in the log as text between `PP-PREVIEW-BEGIN` and `PP-PREVIEW-END` (base64 of a JPEG), to look at without downloading the artifact.
3. Releases: a pre-release such as "AIPlaysAll - V 0.3.1.1" (the version of `VERSION.txt`, its first day, its first build) with the zip.
4. Set the branch rule of section 3 now that the check `build` exists.
5. Download the zip, compare its SHA-256 with the text of the release, unzip, run `AIPlaysAll.exe`.
6. Open the **AI Assistant** (type a question in "Say what you want" at the left of the window, or Ctrl+K, and choose "Let an AI do it"), enter the key on its first page and the token under its **Settings** (section 4), and ask a question about a program.

## 9. Keeping up with Pokémon Automation

This repository shares no history with theirs, so nothing is merged: their commits are taken one by one.

```
git remote add upstream https://github.com/PokemonAutomation/Arduino-Source.git
git fetch upstream
git checkout -b claude/upstream-sync origin/main
git cherry-pick -x <commit>
```

Take them in order, stop at the first conflict (they are in the files of [CHANGES.md](CHANGES.md), section 9), and record in section 1 of CHANGES.md what was taken, what was already here and what was left out. Then open a pull request into `main`: its build and tests say whether it works before it is on the branch. Look at the pictures of the interface test. New source files come with a line in `SourceFiles.cmake`; new programs get a line in the panel list that the new interface reads.

## 10. Licenses and what to say

- The source is MIT (Pokémon Automation's license file stays, with its Copyright line; add yours below it, not instead). [CREDITS.md](CREDITS.md) lists the code, libraries and typefaces of others that come along, with their licenses.
- The builds bring Pokémon Automation's precompiled libraries and resources (`Packages`), which that project gives **for non-commercial use only**: the readme and every release say to use the builds for non-commercial purposes. Keep that sentence.
- The readme says that this is not made, endorsed or supported by Nintendo, Game Freak, Creatures, The Pokémon Company, Anthropic, OpenAI or the Pokémon Automation project, and that questions go to this repository's issues, not to theirs. Keep that too.
