// Project Identifier: 3E33912F8BAA7542FC4A1585D2DB6FE0312615B9

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <getopt.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

namespace {

enum class Area { Wild, Wall, Other };

struct Cage {
    int x;
    int y;
    Area area;
};

struct Tour {
    std::vector<std::size_t> order;
    double length = 0.0;
};

Area classify(int x, int y) {
    if (x < 0 && y < 0) {
        return Area::Wild;
    }
    if ((x == 0 && y <= 0) || (y == 0 && x <= 0)) {
        return Area::Wall;
    }
    return Area::Other;
}

double squaredDistance(const Cage& a, const Cage& b) {
    const double dx = static_cast<double>(a.x) - b.x;
    const double dy = static_cast<double>(a.y) - b.y;
    return dx * dx + dy * dy;
}

double distance(const Cage& a, const Cage& b) {
    return std::sqrt(squaredDistance(a, b));
}

int printMst(const std::vector<Cage>& cages) {
    const std::size_t count = cages.size();
    const double infinity = std::numeric_limits<double>::infinity();
    std::vector<double> bestSquared(count, infinity);
    std::vector<std::size_t> parent(count);
    std::vector<bool> inTree(count, false);
    bestSquared[0] = 0.0;
    double total = 0.0;

    for (std::size_t added = 0; added < count; ++added) {
        std::size_t closest = count;
        double closestSquared = infinity;
        for (std::size_t i = 0; i < count; ++i) {
            if (!inTree[i] && bestSquared[i] < closestSquared) {
                closest = i;
                closestSquared = bestSquared[i];
            }
        }

        if (closest == count) {
            std::cerr << "Cannot construct MST\n";
            return 1;
        }

        inTree[closest] = true;
        total += std::sqrt(closestSquared);
        const Cage& from = cages[closest];
        for (std::size_t i = 0; i < count; ++i) {
            if (inTree[i]) {
                continue;
            }
            const Cage& to = cages[i];
            if (from.area != to.area && from.area != Area::Wall && to.area != Area::Wall) {
                continue;
            }
            // Squared distances preserve the order of individual edges.
            const double cost = squaredDistance(from, to);
            if (cost < bestSquared[i]) {
                bestSquared[i] = cost;
                parent[i] = closest;
            }
        }
    }

    std::cout << std::fixed << std::setprecision(2) << total << '\n';
    for (std::size_t i = 1; i < count; ++i) {
        std::cout << std::min(i, parent[i]) << ' ' << std::max(i, parent[i]) << '\n';
    }
    return 0;
}

Tour findFastTour(const std::vector<Cage>& cages) {
    const std::size_t count = cages.size();
    const double infinity = std::numeric_limits<double>::infinity();
    Tour tour;
    tour.order.reserve(count);
    tour.order.push_back(0);

    struct Candidate {
        std::size_t vertex;
        double nearestSquared;
    };
    std::vector<Candidate> unvisited;
    unvisited.reserve(count - 1);
    for (std::size_t i = 1; i < count; ++i) {
        unvisited.push_back({i, infinity});
    }
    // Store the length of the outgoing edge for each vertex in the tour.
    std::vector<double> outgoingLength(count, 0.0);
    std::size_t lastAdded = 0;

    while (!unvisited.empty()) {
        auto farthestCandidate = unvisited.begin();
        double farthestSquared = -1.0;
        const Cage& latest = cages[lastAdded];
        for (auto candidate = unvisited.begin(); candidate != unvisited.end(); ++candidate) {
            candidate->nearestSquared = std::min(candidate->nearestSquared,
                                                  squaredDistance(cages[candidate->vertex], latest));
            if (candidate->nearestSquared > farthestSquared) {
                farthestCandidate = candidate;
                farthestSquared = candidate->nearestSquared;
            }
        }
        const std::size_t farthest = farthestCandidate->vertex;
        // Keep input order so ties still pick the smallest vertex index.
        unvisited.erase(farthestCandidate);

        auto bestEdge = tour.order.cbegin();
        double bestIncrease = infinity;
        double bestIncoming = 0.0;
        double bestOutgoing = 0.0;
        const double toStart = distance(cages[farthest], cages[0]);
        double incoming = toStart;
        for (auto from = tour.order.cbegin(); from != tour.order.cend(); ++from) {
            const auto to = from + 1;
            const double outgoing = to == tour.order.cend() ? toStart : distance(cages[farthest], cages[*to]);
            const double increase = incoming + outgoing - outgoingLength[*from];
            if (increase < bestIncrease) {
                bestEdge = from;
                bestIncrease = increase;
                bestIncoming = incoming;
                bestOutgoing = outgoing;
            }
            incoming = outgoing;
        }

        outgoingLength[*bestEdge] = bestIncoming;
        outgoingLength[farthest] = bestOutgoing;
        tour.order.insert(bestEdge + 1, farthest);
        lastAdded = farthest;
    }

    for (const std::size_t vertex : tour.order) {
        tour.length += outgoingLength[vertex];
    }
    return tour;
}

void printTour(const Tour& tour) {
    std::cout << std::fixed << std::setprecision(2) << tour.length << '\n';
    std::cout << tour.order.front();
    for (std::size_t i = 1; i < tour.order.size(); ++i) {
        std::cout << ' ' << tour.order[i];
    }
    std::cout << '\n';
}

class OptimalTourSearch {
public:
    explicit OptimalTourSearch(const std::vector<Cage>& cages)
        : best(findFastTour(cages)), path(best.order),
          distances(cages.size(), std::vector<double>(cages.size())),
          mstKeys(cages.size()), inTree(cages.size()) {
        for (std::size_t i = 0; i < cages.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j) {
                const double length = distance(cages[i], cages[j]);
                distances[i][j] = length;
                distances[j][i] = length;
            }
        }
    }

    const Tour& solve() {
        genPerms(1, 0.0);
        return best;
    }

private:
    Tour best;
    std::vector<std::size_t> path;
    std::vector<std::vector<double>> distances;
    std::vector<double> mstKeys;
    std::vector<unsigned char> inTree;

    double remainingMst(std::size_t first) {
        const std::size_t count = path.size() - first;
        if (count == 1) {
            return 0.0;
        }

        // Run Prim on the unvisited suffix, using unrestricted TSP distances.
        const auto& rootEdges = distances[path[first]];
        for (std::size_t i = 1; i < count; ++i) {
            mstKeys[i] = rootEdges[path[first + i]];
            inTree[i] = 0;
        }

        double total = 0.0;
        for (std::size_t added = 1; added < count; ++added) {
            std::size_t closest = 0;
            double shortest = std::numeric_limits<double>::infinity();
            for (std::size_t i = 1; i < count; ++i) {
                if (!inTree[i] && mstKeys[i] < shortest) {
                    shortest = mstKeys[i];
                    closest = i;
                }
            }

            inTree[closest] = 1;
            total += shortest;
            const auto& edges = distances[path[first + closest]];
            for (std::size_t i = 1; i < count; ++i) {
                if (!inTree[i]) {
                    mstKeys[i] = std::min(mstKeys[i], edges[path[first + i]]);
                }
            }
        }
        return total;
    }

    bool promising(std::size_t fixed, double prefixLength) {
        if (prefixLength >= best.length) {
            return false;
        }
        // For a short suffix, enumerating it is cheap enough to skip Prim.
        if (path.size() - fixed <= 4) {
            return true;
        }

        const auto& startEdges = distances[path.front()];
        const auto& endEdges = distances[path[fixed - 1]];
        double startArm = std::numeric_limits<double>::infinity();
        double endArm = std::numeric_limits<double>::infinity();
        for (std::size_t i = fixed; i < path.size(); ++i) {
            startArm = std::min(startArm, startEdges[path[i]]);
            endArm = std::min(endArm, endEdges[path[i]]);
        }

        // Any completion needs both arms and a connected path through the suffix.
        const double partialBound = prefixLength + startArm + endArm;
        return partialBound < best.length && partialBound + remainingMst(fixed) < best.length;
    }

    void genPerms(std::size_t fixed, double prefixLength) {
        if (fixed == path.size()) {
            const double length = prefixLength + distances[path.back()][path.front()];
            if (length < best.length) {
                best.length = length;
                best.order = path;
            }
            return;
        }
        if (!promising(fixed, prefixLength)) {
            return;
        }

        const auto& edges = distances[path[fixed - 1]];
        for (std::size_t i = fixed; i < path.size(); ++i) {
            std::swap(path[fixed], path[i]);
            genPerms(fixed + 1, prefixLength + edges[path[fixed]]);
            std::swap(path[fixed], path[i]);
        }
    }
};

} // namespace

int main(int argc, char* argv[]) {
    const option options[] = {
        {"mode", required_argument, nullptr, 'm'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0},
    };
    std::string_view mode;
    opterr = 0;
    int flag;
    while ((flag = getopt_long(argc, argv, "m:h", options, nullptr)) != -1) {
        switch (flag) {
        case 'm':
            mode = optarg;
            if (mode != "MST" && mode != "FASTTSP" && mode != "OPTTSP") {
                std::cerr << "Error: Invalid mode\n";
                return 1;
            }
            break;
        case 'h':
            std::cout << "Usage: zoo --mode {MST|FASTTSP|OPTTSP} < input.txt\n"
                      << "MST: Find a minimum spanning tree connecting the cages.\n"
                      << "FASTTSP: Find a short tour visiting all cages.\n"
                      << "OPTTSP: Find a shortest tour visiting all cages.\n";
            return 0;
        default:
            std::cerr << "Error: Invalid command line option\n";
            return 1;
        }
    }
    if (mode.empty()) {
        std::cerr << "Error: No mode specified\n";
        return 1;
    }

    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::size_t count = 0;
    const bool isMst = mode == "MST";
    const std::size_t minimumCount = isMst ? 2 : 3;
    if (!(std::cin >> count) || count < minimumCount) {
        std::cerr << (isMst ? "Cannot construct MST\n" : "Cannot construct tour\n");
        return 1;
    }
    std::vector<Cage> cages;
    cages.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        int x = 0;
        int y = 0;
        std::cin >> x >> y;
        cages.push_back({x, y, isMst ? classify(x, y) : Area::Other});
    }
    if (isMst) {
        return printMst(cages);
    }
    if (mode == "FASTTSP") {
        printTour(findFastTour(cages));
    } else {
        OptimalTourSearch search(cages);
        printTour(search.solve());
    }
    return 0;
}
