#pragma once
namespace banapig {
// A headless installer command, dispatched before constructing QApplication.
int runInstallerCommand(int argc,char** argv);
}
