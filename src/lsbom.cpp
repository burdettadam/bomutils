/*
  lsbom.cpp - list the contents of bom files

  Copyright (C) 2013 Fabian Renn - fabian.renn (at) gmail.com

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2, or (at your option)
  any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston MA  02110-1301 USA.

  Initial work done by Joseph Coffland and Julian Devlin.
  Numerous further improvements by Baron Roberts.
*/
#include "bom.h"
#include "BomReader.h"
#include <iterator>
#include <algorithm>
#include <stdexcept>

#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <map>

// NOTE: Windows does not have several of these headers
#include <string.h>
#if defined(WINDOWS)
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif
#include <stdlib.h>
#include <unistd.h> // For getopt
#include <ctype.h>

using namespace std;

// Pass -D to enable debug outputs
#define DEBUG(level, msg)                                               \
  if (level <= debug) {cout << "DEBUG(" << level << "): " << msg << endl;}

enum {
  LIST_FILES = 1 << 0,
  LIST_DIRS  = 1 << 1,
  LIST_LINKS = 1 << 2,
  LIST_BDEVS = 1 << 3,
  LIST_CDEVS = 1 << 4,
  LIST_ALL = 0x1f,
};


static int debug = 0;
void short_usage() {
  cout << "Usage: lsbom [-h] [-s] [-f] [-d] [-l] [-b] [-c] [-m] [-x]\n"
       << "\t"
#if 0
    "[--arch archVal] "
#endif
    "[-p parameters] bom ..." << endl;
}


void usage_error(const char *msg) {
  cout << msg << endl;
  short_usage();
  exit(1);
}


void usage() {
  short_usage();
  cout << "\n"
    "\t-h              print full usage\n"
    "\t-s              print pathnames only\n"
    "\t-f              list files\n"
    "\t-d              list directories\n"
    "\t-l              list symbolic links\n"
    "\t-b              list block devices\n"
    "\t-c              list character devices\n"
    "\t-m              print modified times\n"
    "\t-x              suppress modes for directories and symlinks\n"
#if 0
    "\t--arch archVal  print info for architecture archVal (\"ppc\", "
    "\"i386\", \"hppa\", \"sparc\", etc)\n"
#endif
    "\t-p parameters   print only some of the results.  EACH OPTION CAN "
    "ONLY BE USED ONCE\n"
    "\t\tParameters:\n"
    "\t\t\tf    file name\n"
    "\t\t\tF    file name with quotes (i.e. \"/usr/bin/lsbom\")\n"
    "\t\t\tm    file mode (permissions)\n"
    "\t\t\tM    symbolic file mode\n"
    "\t\t\tg    group id\n"
    "\t\t\tG    group name\n"
    "\t\t\tu    user id\n"
    "\t\t\tU    user name\n"
    "\t\t\tt    mod time\n"
    "\t\t\tT    formatted mod time\n"
    "\t\t\ts    file size\n"
    "\t\t\tS    formatted size\n"
    "\t\t\tc    32-bit checksum\n"
    "\t\t\t/    user id/group id\n"
    "\t\t\t?    user name/group name\n"
    "\t\t\tl    link name\n"
    "\t\t\tL    quoted link name\n"
    "\t\t\t0    device type\n"
    "\t\t\t1    device major\n"
    "\t\t\t2    device minor\n"
       << flush;
}


void error(const char *msg) {
  cerr << msg << endl;
  exit(1);
}


int main(int argc, char *argv[]) {
  bool suppressDirSimModes = false;
  bool suppressDevSize = false;
  bool pathsOnly = false;
  int listType = 0;
  char params[16] = "";

  while (true) {
    signed char c = getopt(argc, argv, "hsfdlbcmxp:D::");
    if (c == -1) {
      break;
    }

    switch (c) {
    case 'h':
      usage();
      exit(0);
    case 's':
      pathsOnly = true;
      break;
    case 'f':
      listType |= LIST_FILES;
      break;
    case 'd':
      listType |= LIST_DIRS;
      break;
    case 'l':
      listType |= LIST_LINKS;
      break;
    case 'b':
      listType |= LIST_BDEVS;
      break;
    case 'c':
      listType |= LIST_CDEVS;
      break;
    case 'm':
      strcat(params, "T");
      break;
    case 'x':
      suppressDirSimModes = true;
      break;
    case 'a':
      usage_error("--arch not supported");
      break;
    case 'p':
      if (15 < strlen(optarg)) {
        usage_error("Too many parameters");
      }
      strcpy(params, optarg);
      break;
    case 'D':
      if (optarg) {
        debug = atoi(optarg);
      }
      else {
        debug++;
      }
      break;
    case ':':
    case '?':
      short_usage();
      exit(1);
      break;
    }
  }

  if (optind == argc) {
    usage();
    exit(1);
  }

  if (listType == 0) {
    listType = LIST_ALL;
  }
  if (!params[0]) {
    strcpy(params, "fm/scl0");
    suppressDevSize = true;
  }

  for (int i = optind; i < argc; i++) {
    ifstream f(argv[i], ios::in | ios::binary);
    
    if (!f.is_open()) {
      cerr << "Unable to open file: \"" << argv[i] << "\"" << endl;
      return 1;
    }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
    try {
        for (const auto& entry : installerinfra::readBom(bytes, debug>=2 ? &cout : nullptr)) {
            const auto& filename = entry.path;
            // Check type
            switch (entry.type) {
            case TYPE_FILE:
              if (!(LIST_FILES & listType)) {
                continue;
              }
              break;
            case TYPE_DIR:
              if (!(LIST_DIRS & listType)) {
                continue;
              }
              break;
            case TYPE_LINK:
              if (!(LIST_LINKS & listType)) {
                continue;
              }
              break;
            case TYPE_DEV: {
              uint16_t mode = entry.mode;
              bool isBlock = mode & 0x4000;
              if (isBlock && !(LIST_BDEVS & listType)) {
                continue;
              }
              if (!isBlock && !(LIST_CDEVS & listType)) {
                continue;
              }
              break;
            }
            }
            if (pathsOnly) {
              cout << filename;
            } else {
              // Print requested parameters
              // Fields that do not apply to the entry print nothing and are not
              // separated: the tab goes in front of a field that has output.
              bool anyPrinted = false;
              for (unsigned j = 0; params[j]; j++) {
                ostringstream field;

                switch (params[j]) {
                case 'f':
                  field << filename;
                  goto fieldDone;
                case 'F':
                  field << '"' << filename << '"';
                  goto fieldDone;
                case 'g':
                  field << dec << entry.gid;
                  goto fieldDone;
                case 'G':
                  error("Group name not yet supported");
                  break;
                case 'u':
                  field << dec << entry.uid;
                  goto fieldDone;
                case 'U':
                  error("User name not yet supported");
                  break;
                case '/':
                  field << dec << entry.uid << '/' << entry.gid;
                  goto fieldDone;
                case '?':
                  error("User/group name not yet supported");
                  break;

                default:
                  if (!suppressDirSimModes || (entry.type != TYPE_DIR && entry.type != TYPE_LINK)) {
                    switch (params[j]) {
                    case 'm':
                      field << oct << entry.mode;
                      goto fieldDone;
                    case 'M':
                      error("Symbolic mode not yet supported");
                      break;
                    }
                  }

                  if (entry.type == TYPE_FILE || entry.type == TYPE_LINK) {
                    switch (params[j]) {
                    case 't':
                      field << dec << entry.mtime;
                      goto fieldDone;
                    case 'T':
                      error("Formated mod time not yet supported");
                      break;
                    case 'c':
                      field << dec << entry.checksumOrDevice;
                      goto fieldDone;
                    }
                  }

                  if (entry.type != TYPE_DIR && (!suppressDevSize || entry.type != TYPE_DEV)) {
                    switch (params[j]) {
                    case 's':
                      field << dec << entry.size32;
                      goto fieldDone;
                    case 'S':
                      error("Formated size not yet supported");
                      break;
                    }
                  }

                  if (entry.type == TYPE_LINK) {
                    switch (params[j]) {
                    case 'l':
                      field << entry.linkTarget;
                      goto fieldDone;
                    case 'L':
                      field << '"' << entry.linkTarget << '"';
                      goto fieldDone;
                    }
                  }

                  if (entry.type == TYPE_DEV) {
                    uint32_t devType = entry.checksumOrDevice;

                    switch (params[j]) {
                    case '0':
                      field << dec << devType;
                      goto fieldDone;
                    case '1':
                      field << dec << (devType >> 24);
                      goto fieldDone;
                    case '2':
                      field << dec << (devType & 0xff);
                      goto fieldDone;
                    }
                  }
                }

              fieldDone:
                if (!field.str().empty()) {
                  if (anyPrinted) {
                    cout << '\t';
                  }
                  cout << field.str();
                  anyPrinted = true;
                }
              }
            }
            cout << '\n';

            DEBUG(1, "id=0x" << hex << entry.id
                     << " parent=0x" << entry.parent
                     << " type=" << dec << unsigned(entry.type)
                     << " unknown0=" << unsigned(entry.unknown0)
                     << " architecture=0x" << hex << entry.architecture
                     << " unknown1=" << dec << unsigned(entry.unknown1)
                     << " length2=" << entry.attributesLength);
            if (debug>3) {
              // All offsets and lengths originate in the checked shared reader.
              // Keep stream formatting local and include every byte, including
              // the final short row.
              for(size_t pos=0;pos<entry.attributesLength;pos+=16) {
                std::ostringstream row;
                size_t n=std::min<size_t>(16,entry.attributesLength-pos);
                for(size_t j=0;j<16;++j) {
                  if(j==8) row << ' ';
                  if(j<n) row << "0x" << hex << setw(2) << setfill('0')
                              << unsigned(bytes[entry.attributesOffset+pos+j]) << ' ';
                  else row << "     ";
                }
                row << ' ';
                for(size_t j=0;j<n;++j) {
                  unsigned char c=bytes[entry.attributesOffset+pos+j];
                  row << (isprint(c)?char(c):'.');
                }
                cout << row.str() << '\n';
              }
            }
        }
    } catch (const std::exception& ex) {
        cerr << ex.what() << endl;
        return 1;
    }
  }

  cout << flush;

  return 0;
}
