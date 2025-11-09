#include "process.h"
#include <string>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <pwd.h>
#include <vector>

using namespace std;

ProcessInfo readProcess(int pid, long page_size_kb) {
    ProcessInfo p;
    p.pid = pid;

    // Read /proc/[pid]/stat
    string stat_path = "/proc/" + to_string(pid) + "/stat";
    ifstream fs(stat_path);
    if (!fs) return p;

    string line;
    getline(fs, line);
    if (line.empty()) return p;

    // Extract process name between parentheses
    size_t lparen = line.find('(');
    size_t rparen = line.rfind(')');
    if (lparen == string::npos || rparen == string::npos || rparen <= lparen)
        return p;

    p.cmd = line.substr(lparen + 1, rparen - lparen - 1);

    // Tokenize the rest
    istringstream ss(line.substr(rparen + 2));
    vector<string> toks;
    string token;
    while (ss >> token) toks.push_back(token);
    if (toks.size() < 15) return p;

    // utime (14th), stime (15th) fields (relative positions after cmd)
    unsigned long utime = stoul(toks[11]);
    unsigned long stime = stoul(toks[12]);
    p.utime = utime;
    p.stime = stime;
    p.total_time = utime + stime;

    // rss (resident set size) ~ field index 23 overall -> here at index 21 after cmd
    long rss_pages = 0;
    if (toks.size() > 21) rss_pages = stol(toks[21]);
    p.rss = rss_pages * page_size_kb;

    // Get user from /proc/[pid]/status
    string status_path = "/proc/" + to_string(pid) + "/status";
    ifstream sf(status_path);
    if (sf) {
        string line2;
        while (getline(sf, line2)) {
            if (line2.rfind("Uid:", 0) == 0) {
                istringstream s2(line2);
                string k;
                int uid;
                s2 >> k >> uid;
                struct passwd *pw = getpwuid(uid);
                if (pw)
                    p.user = pw->pw_name;
                else
                    p.user = to_string(uid);
                break;
            }
        }
    } else {
        p.user = "?";
    }

    return p;
}
