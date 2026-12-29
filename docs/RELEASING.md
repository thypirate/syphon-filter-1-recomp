# Releasing

The steps are the same in every port and are in the shared guide, `port-common/docs/RELEASING.md`
([on GitHub](https://github.com/thypirate/psx-port-common/blob/main/docs/RELEASING.md)).
Read it first. This file has only what is different here.

The guide's sections: "Versions", "Test build after every push", "1. Prepare", "2. Playtest" (the zip, the kit, the
setup launcher), "3. Publish", "Releasing fixes without what came after them (release branch)".

## This port's values

The names the guide writes as `<PRODUCT>`, `<ENV_PREFIX>` and so on are in `packaging/port.env`.

| | |
|---|---|
| Disc | one: Syphon Filter (USA v1.1), SCUS-94240 |
| Setup launcher | `SyphonFilter.exe`, built with `-DSF1_SETUP_HOST=ON` |
| Game | `SyphonFilter_Recompiled.exe` |
| Developer build folder | `build-win` (`CLAUDE.md`, "Windows build") |
| Disc image the exe audit reads | `disc/Syphon Filter (v1.1).bin`, or `SF1_DISC_BIN` |
| Debug port of the test build | 4699 |
| Skip one test build | `SF1_NO_TEST_BUILD=1 git push` |

## Kit test

Each build of the kit must boot to the title and start a mission.
