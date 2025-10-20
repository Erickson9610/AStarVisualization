/*
Developed by Branden Erickson
May 4, 2024

This program benchmarks the performance of Dijkstra's Shortest Path Algorithm, A*, and A* with Edge Count Heuristic.

*/

#include <iostream>
#include <time.h>
#include <map>
#include <utility>
#include <chrono>
#include <list>
#include <string>
using namespace std;

// used to determine whether the graph is a free-form tree or a grid
enum Type // deprecated
{
	GRID,
	TREE,
	NONE
};

// a node connects to other nodes via edges
class Node
{
public:
	bool operator< (const Node* lhs) const
	{
		return id < lhs->id;
	}

	Node(int id, float x, float y)
	{
		this->id = id;
		this->coordinates.first = x;
		this->coordinates.second = y;
	}

	~Node()
	{
		edges.clear();
		//cout << "Node " << this->id << " at (" << coordinates.first << "," << coordinates.second << ") is being deleted." << endl;
	}

	// getters
	pair<float, float> getCoordinates() const { return coordinates; }
	map<Node*, float> getEdges() const { return edges; }
	int getID() const { return id; }
	string formatCoordinates()
	{
		return "(" + to_string(coordinates.first) + "," + to_string(coordinates.second) + ")";
	}
	string formatCoordinatesInt()
	{
		return "(" + to_string((int)coordinates.first) + "," + to_string((int)coordinates.second) + ")";
	}
	void listEdges()
	{
		for (auto it = edges.begin(); it != edges.end(); it++)
		{
			cout << formatCoordinates() << "->" << (*it).first->formatCoordinates() << endl;
		}
	}

	// setters
	void setCoordinates(float x, float y)
	{
		coordinates.first = x;
		coordinates.second = y;
	}
	void addEdge(Node* target, float weight)
	{
		weight = abs(weight); // negative weights are not allowed
		edges.insert(pair<Node*, float>(target, weight));
	}
	void setID(int id)
	{
		this->id = id;
	}
private:
	pair<float, float> coordinates; // used for Euclidean heuristic in A*
	map<Node*, float> edges; // <connected Node, edge weight> outgoing edges
	int id; // numeric id of node, to put in open/closed list
};

// a graph is run by an algorithm
class Graph
{
public:
	Graph()
	{
		totalNodes = 0;
		start = nullptr;
		end = nullptr;
	}

	~Graph()
	{
		clear();

	}



	// generates a 2D grid of tiles, which is randomly filled in
	void generateGrid(int width, int height, int seed, float density)
	{
		// generate a grid only if the type of graph hasn't been determined yet
		if (type != NONE) return;
		type = GRID;

		// bounds check for dimension. [2,2] is the minimum size.
		if (width < 2) width = 2;
		if (height < 2) height = 2;

		// save width and height for future drawing
		this->width = width;
		this->height = height;

		// truncate density to [0, 1]
		density >= 1 ? density = 1 : density = density - floor(density);

		// seed random
		srand(seed);

		// determine where Start and End nodes will be located
		int start_x = 0;
		int start_y = 0;
		int end_x = 0;
		int end_y = 0;

		while ((start_x == end_x) and (start_y == end_y)) // if start and end nodes have the same position, choose different coordinates for them
		{
			start_x = rand() % width;
			start_y = rand() % height;
			end_x = rand() % width;
			end_y = rand() % height;
			if (width * height < 2) break; // this should never happen. The grid cannot find a unique location for the start and end nodes
		}

		// DEBUG: set start to top left and end to bottom right
		//start_x = 0;
		//start_y = 0;
		//end_x = width - 1;
		//end_y = height - 1;
		
		cout << "%% Generating grid... %%" << endl;
		cout << "| Start: (" << start_x << ", " << start_y << ")" << endl;
		cout << "| End:   (" << end_x << ", " << end_y << ")" << endl;
		cout << "| Seed: " << seed << endl;
		cout << "| Dimensions: [" << width << " x " << height << "]" << endl;
		cout << "| Density: " << density * 100 << "%" << endl;
		cout << endl;

		// generate width x height Nodes, with a probability of being skipped
		for (int row = 0; row < height; row++)
		{
			for (int col = 0; col < width; col++)
			{
				if (col == start_x and row == start_y) // start
				{
					Node* node = new Node(totalNodes, col, row);
					totalNodes++;
					start = node;
					listOfNodes.push_back(node);
					//cout << "S";
				}
				else if (col == end_x and row == end_y) // end
				{
					Node* node = new Node(totalNodes, col, row);
					totalNodes++;
					end = node;
					listOfNodes.push_back(node);
					//cout << "E";
				}
				else if ((static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) > density) // blocked off
				{
					//cout << "#";
				}
				else // accessible
				{
					Node* node = new Node(totalNodes, col, row);
					totalNodes++;
					listOfNodes.push_back(node);
					//cout << ".";
				}
			}
			//cout << endl;
		}
		//cout << endl;

		

		// At this point, the list of nodes is populated.
		// Now, the edges between nodes need to be added.

		/*
			...
			...
			...
			
			(0,0)
			(1,0)
			(2,0)
			(0,1)
			(1,1)
			(2,1)
			(0,2)
			(1,2)
			(2,2)
		
			Nodes are sorted by Y, then by X
			 **This is because of the order of generation and insertion being preserved**

			Iterate through the list, and compare each node with
			another to determine neighborship

			Test to see if there is a node for:
				(x-1,y)
				(x+1,y)
				(x,y-1)
				(x,y+1)

			#.
			..

			0: (1,0)
			1: (0,1)
			2: (1,1)

			0:
				(0,0) does not exist
				(2,0) does not exist
				(1,-1) does not exist
				(1,1) exists, link both nodes with edge

			...and so on.
			Only check nodes in the list which are near the correct x or y
			Note: as a result, lists with a higher width take longer
		*/

		int node_x = 0;
		int node_y = 0;
		int look_x = 0;
		int look_y = 0;
		float weight = 1;

		// for every node in the list
		for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
		{
			node_x = (*it)->getCoordinates().first;
			node_y = (*it)->getCoordinates().second;

			// look at nodes within the range (0, y-1) through (x+1, y+1)
			for (auto jt = listOfNodes.begin(); jt != listOfNodes.end(); jt++)
			{
				look_x = (*jt)->getCoordinates().first;
				look_y = (*jt)->getCoordinates().second;


				// if look_y is less than node_y - 1, skip forward some
				// also if look_x is less than node_x - 1
				// this gets the look node within (node_x +- 1, node_y +- 1)
				while ((look_y < node_y - 1) or (look_x < node_x - 1))
				{
					advance(jt, 1);
					// if advance takes us out of bounds, break. Prevents a rare crash where jt is incremented past the end
					if (jt == listOfNodes.end()) break;
					look_x = (*jt)->getCoordinates().first;
					look_y = (*jt)->getCoordinates().second;
				}

				// if look_y > node_y + 1, the search may end
				// also if look_y = node_y + 1 and look_x > node_x
				if ((look_y > node_y + 1) or ((look_y == node_y) and (look_x > node_x)))
				{
					break;
				}

				// connect nodes if a match is found
				// find (x, y-1)
				if (look_x == node_x and look_y == node_y - 1)
				{
					// test weight
					//node_y == 0 ? weight = 50 : weight = 1;
					weight = 1;
					connectNodes(*(it), *(jt), weight, weight);
				}
				// find (x-1,y)
				else if (look_x == node_x - 1 and look_y == node_y)
				{
					// test weight
					//node_y == 0 ? weight = 50 : weight = 1;
					weight = 1;
					connectNodes(*(it), *(jt), weight, weight);
				}
				// find (x+1,y)
				else if (look_x == node_x + 1 and look_y == node_y)
				{
					// test weight
					//node_y == 0 ? weight = 50 : weight = 1;
					weight = 1;
					connectNodes(*(it), *(jt), weight, weight);
				}
				// find (x, y+1)
				else if (look_x == node_x and look_y == node_y + 1)
				{
					// test weight
					//node_y == 0 ? weight = 50 : weight = 1;
					weight = 1;
					connectNodes(*(it), *(jt), weight, weight);
				}
				if (jt == listOfNodes.end()) break; // prevents a rare crash where jt is incremented past the end
			}


		}

	}

	void connectNodes(Node* first, Node* second, float weightFS, float weightSF)
	{
		first->addEdge(second, weightFS);
		second->addEdge(first, weightSF);
	}

	void draw()
	{
		switch (type)
		{
		case GRID:
			drawGrid();
			break;
		default:
			// just print a list of items
			for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
			{
				cout << "Node " << (*it)->getID() << " at (" << (*it)->getCoordinates().first << "," << (*it)->getCoordinates().second << ")" << endl;
			}
		}
	}

	void drawGrid()
	{
		if (type != GRID) return;

		int last_x = -1; // set to -1 to add one to the initial calculation
		int last_y = 0;
		int node_x = 0;
		int node_y = 0;
		int symbolsPrinted = 0;

		// draw top border
		for (int i = 0; i < width + 1; i++)
		{
			cout << "@";
		}

		// iterate through the nodes
		for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
		{
			node_x = (*it)->getCoordinates().first;
			node_y = (*it)->getCoordinates().second;

			// print spaces until next node
			for (int i = 0; i < getNumberOfBlanks(last_x, last_y, node_x, node_y, width); i++)
			{
				if (symbolsPrinted % width == 0) cout << "@" << endl << "@";
				cout << "#";
				symbolsPrinted++;
			}

			// print the next node
			if (symbolsPrinted % width == 0) cout << "@" << endl << "@";
			cout << getNodeSymbol(*(it));
			symbolsPrinted++;


			last_x = node_x;
			last_y = node_y;
		}

		// print blank symbols after last node
		for (int i = symbolsPrinted; i < width * height; i++)
		{
			if (symbolsPrinted % width == 0) cout << "@" << endl << "@";
			cout << "#";
			symbolsPrinted++;
		}
		cout << "@" << endl;

		// draw bottom border
		for (int i = 0; i < width + 2; i++)
		{
			cout << "@";
		}
		cout << endl;

		cout << endl;
	}

	int getNumberOfBlanks(int last_x, int last_y, int node_x, int node_y, int width)
	{
		/*
			#.#
			###
			##.

			(-1,0) to (1,0) should draw 1 blank.
				node_y - last_y = 0 * width = 0
				node_x - last_x = 1 - -1 = 2
				total = 0 + 2 = 2 - 1 = 1
			(1,0) to (2,2) should draw 6 blanks.
				node_y - last_y = 2 - 0 = 2 * width = 6
				node_x - last_x = 2 - 1 = 1
				total = 6 + 1 = 7 - 1 = 6

			#..
				
			(1,0) to (2,0) should draw 0 blanks.
				node_y - last_y = 0 * width = 0
				node_x - last_x = 2 - 1 = 1
				total = 0 + 1 = 1 - 1 = 0

			#.
			.#

			(1,0) to (0,1) should draw 0 blanks
				node_y - last_y = 1 - 0 = 1 * width = 2
				node_x - last_x = 0 - 1 = -1
				total = 2 + -1 = 1 - 1 = 0
		
		*/
		return ((node_y - last_y) * width) + (node_x - last_x) - 1;
	}

	char getNodeSymbol(Node* node)
	{
		// return 'S' if node is start node
		if (node->getID() == start->getID())
		{
			return 'S';
		}
		// return 'E' if node is end node
		else if (node->getID() == end->getID())
		{
			return 'E';
		}
		// return '.' otherwise
		else return ' ';
	}

	void printEdges()
	{
		for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
		{
			(*it)->listEdges();
		}
	}

	void addNode(Node* node)
	{
		// if start or end are nullptr, this is the first node in the graph
		if (start == nullptr || end == nullptr)
		{
			start = node;
			end = node;
		}

		node->setID(totalNodes);
		totalNodes++;
	}

	void addEdge(Node* prev, Node* next, float weight)
	{
		prev->addEdge(next, weight);
	}

	// clears the graph, resetting its state
	void clear()
	{
		// delete all allocated memory
		for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
		{
			delete (*it);
		}
		listOfNodes.clear();
		totalNodes = 0;
		start = nullptr;
		end = nullptr;
		type = NONE;
		width = 0;
		height = 0;
	}

	// getters
	int getTotalNodes() const { return totalNodes; }
	Node* getStartNode() const { return start; }
	Node* getEndNode() const { return end; }
	Type getGraphType() const { return type; }
	list<Node*> getListOfNodes() const { return listOfNodes; }
	int getWidth() const { return width; }
	int getHeight() const { return height; }

	// setters
	void setStartNode(Node* node) { start = node; }
	void setEndNode(Node* node) { end = node; }
private:
	int totalNodes; // also used as the id for the nodes as it increments
	Node* start;
	Node* end;
	Type type = NONE;
	list<Node*> listOfNodes;
	int width = 0;
	int height = 0;
};

// an algorithm is applied to a graph to find the shortest path
class Algorithm
{
public:
	// assign a graph to the algorithm
	void setGraph(Graph* graph)
	{
		this->graph = graph;
	}

	// get the name of the algorithm
	virtual string getAlgorithmName()
	{
		return name;
	}

	// run the selected algorithm
	virtual string run(int, bool) = 0;
protected:
	Graph* graph = nullptr;
private:
	string name = "Algorithm";
};

// implementation of Dijkstra's Algorithm
class Dijkstra : public Algorithm
{
public:
	string run(int numTrials, bool printOutput)
	{
		Node* start = graph->getStartNode();
		Node* end = graph->getEndNode();
		Node* curr = start;
		Node* look = nullptr;
		map<Node*, float> currEdges = curr->getEdges();
		bool inClosed = false;
		float cost = FLT_MAX;
		float currCost = FLT_MAX;
		unsigned int trialTimeSum = 0;
		unsigned int minTime = UINT_MAX;
		unsigned int maxTime = 0;
		int nodesInPath = 0;
		string data = "";
		
		traceTable.clear();
		open.clear();
		closed.clear();
		endIsFound = false;

		if (printOutput) cout << "%% " << getAlgorithmName() << " %%" << endl;
		// run algorithm for specified number of times to record an average time, since the path itself won't change
		for (int trial = 0; trial < numTrials; trial++)
		{
			auto time_begin = chrono::high_resolution_clock::now(); // begin timer now

			// add start node to open list
			open.push_back(start);
			traceTable[start] = make_pair(start, 0.0);// +calculateHeuristic(start)); // cost with self is 0

			// while open list is not empty, or if the end is not found while allowed to quit early
			while ((not open.empty() and (quitAfterEnd() and not endIsFound)) or (not open.empty() and (not quitAfterEnd())))
			{
				currEdges = curr->getEdges();
				currCost = traceTable.find(curr)->second.second;

				// iterate through the outgoing edges
				for (auto it = currEdges.begin(); it != currEdges.end(); it++)
				{
					look = (*it).first; // the node connected by this edge
					cost = (*it).second + traceTable.find(curr)->second.second; // edge cost

					// compare cost for curr -> look
					// regardless if look is in closed list, if the cost to get to look is cheaper
					// via curr, then update the tracetable
					
					// if look is already in trace table, compare and update with shorter path
					if (traceTable.find(look) != traceTable.end())
					{
						// look is in trace table, so compare cost
						// cost is f(n), which is g(n), the weight of the edge, plus h(n), the heuristic
						// f(n) = g(n) + h(n)
						if ((currCost) > cost)
						{
							// the look node is cheaper to access than the current node is
							// update the trace table with the new connection, look via curr with cost
							traceTable[look] = make_pair(curr, cost);
						}
					}
					else // otherwise if it's not in trace table, add it there
					{
						// add entry to trace table
						traceTable[look] = make_pair(curr, cost);
					}


					//cout << look->formatCoordinatesInt() << "\t";
					// see if the node connected by this edge is in the closed list
					for (auto jt = closed.begin(); jt != closed.end(); jt++)
					{
						// if this edge leads to a node found in the closed list,
						// mark it as unavailable to add to open list
						if (look == (*jt))
						{
							inClosed = true;
							//break;
						}
					}
					// if this edge leads to a node which is not yet in the closed list
					if (not inClosed)
					{
						// this node can be put into the open list
						open.push_back((*it).first);



						// additionally, see if this is the end node
						if ((*it).first->getID() == end->getID())
						{
							// if so, mark end as found
							// A* will end here, but Dijkstra keeps going.
							endIsFound = true;
							if (quitAfterEnd() and endIsFound) break;
						}
					}
					inClosed = false;
				}

				// add current node to closed list
				open.remove(curr);
				closed.push_back(curr);

				// choose next node to search
				if (not open.empty())
				{
					// choose the node with the least cost
					// iterate through
					currCost = FLT_MAX;
					cost = FLT_MAX;
					curr = nullptr;

					// search nodes in open list
					for (auto it = open.begin(); it != open.end(); it++)
					{
						// find node in trace table
						// then compare cost
						if (traceTable.find((*it)) != traceTable.end())
						{
							// the heuristic is only used when determining the next node to search from and add to the closed list
							cost = traceTable.find((*it))->second.second + calculateHeuristic((*it)); 
							if (cost < currCost)
							{
								currCost = cost;
								curr = (*it);
							}
						}
					}
				}
			}
			// quit early if there is no path found
			if (not endIsFound)
			{
				break;
			}

			auto time_end = chrono::high_resolution_clock::now();
			auto time_duration = chrono::duration_cast<chrono::microseconds>(time_end - time_begin);

			// calculate min and max
			if (time_duration.count() < minTime)
			{
				minTime = time_duration.count();
			}
			if (time_duration.count() > maxTime)
			{
				maxTime = time_duration.count();
			}
			
			// reset the graph to begin again, if not on the last trial
			if (trial < numTrials - 1)
			{
				curr = start;
				look = nullptr;

				endIsFound = false;

				currEdges.clear();
				currEdges = curr->getEdges();
				traceTable.clear();
				open.clear();
				closed.clear();

				inClosed = false;
				cost = FLT_MAX;
				currCost = FLT_MAX;
			}
			trialTimeSum += time_duration.count();
		}

		// report if a path can be made
		if (endIsFound)
		{
			if (printOutput)
			{
				// report number of nodes discovered
				cout << "| Discovered: " << traceTable.size() << " node(s) out of " << graph->getTotalNodes() << " nodes. " << ((float)traceTable.size() / (float)graph->getTotalNodes()) * 100 << "% of nodes." << endl;

				// report number of nodes visited
				cout << "| Visited: " << closed.size() << " node(s) out of " << graph->getTotalNodes() << " nodes (in closed list). " << ((float)closed.size() / (float)graph->getTotalNodes()) * 100 << "% of nodes." << endl;

				// report time searched
				cout << "| Average Elapsed Time: " << (trialTimeSum / (float)numTrials) << " microseconds over " << numTrials << " trials." << endl;
				cout << "| [Min, Max] Elapsed Time: [" << minTime << ", " << maxTime << "]." << endl;
			}

			nodesInPath = 0;

			curr = end;
			while (curr != start)
			{
				//cout << traceTable.find(curr)->second.first->formatCoordinatesInt() << " connects to " << curr->formatCoordinatesInt() << endl;
				curr = traceTable.find(curr)->second.first;
				nodesInPath++;
			}
			nodesInPath++;
			if (printOutput) cout << "| Path Length: " << nodesInPath << " nodes, including Start and End." << endl;
			data = to_string(traceTable.size()) + "," + to_string(closed.size()) + "," + to_string((trialTimeSum / (float)numTrials));
		}
		else
		{
			if (printOutput) cout << "| The end node is unreachable. No path is found." << endl;
			data = "null";
		}
		if (printOutput) cout << endl;

		// draw output
		if (graph->getGraphType() == GRID and printOutput) // grid
		{
			// sort nodes by ID to prepare to print. Node IDs for grids are naturally sorted by y and then by x for grids
			closed.sort([](Node* first, Node* second) { return first->getID() < second->getID(); });
			int width = graph->getWidth();
			int height = graph->getHeight();
			list<Node*> listOfNodes = graph->getListOfNodes();

			int last_x = -1; // set to -1 to add one to the initial calculation
			int last_y = 0;
			int node_x = 0;
			int node_y = 0;
			int symbolsPrinted = 0;

			// draw top border
			for (int i = 0; i < width + 1; i++)
			{
				cout << "@";
			}

			// iterate through the nodes
			for (auto it = listOfNodes.begin(); it != listOfNodes.end(); it++)
			{
				node_x = (*it)->getCoordinates().first;
				node_y = (*it)->getCoordinates().second;

				// print spaces until next node
				for (int i = 0; i < (((node_y - last_y) * width) + (node_x - last_x) - 1); i++)
				{
					if (symbolsPrinted % width == 0) cout << "@" << endl << "@";
					cout << "#";
					symbolsPrinted++;
				}

				// print the next node
				if (symbolsPrinted % width == 0) cout << "@" << endl << "@";

				cout << getNodeSymbol(*(it));
				symbolsPrinted++;

				last_x = node_x;
				last_y = node_y;
			}

			// print blank symbols after last node
			for (int i = symbolsPrinted; i < width * height; i++)
			{
				if (symbolsPrinted % width == 0) cout << "@" << endl << "@";
				cout << "#";
				symbolsPrinted++;
			}
			cout << "@" << endl;

			// draw bottom border
			for (int i = 0; i < width + 2; i++)
			{
				cout << "@";
			}
			cout << endl;

			cout << endl;
		}
		return data;
	}
	string getAlgorithmName()
	{
		return name;
	}
protected:
	virtual float calculateHeuristic(Node* look)
	{
		// Dijkstra's Algorithm has no heuristic.
		return 0;
	}
	virtual bool quitAfterEnd()
	{
		// Dijkstra must check all nodes.
		return false;
	}
	char getNodeSymbol(Node* node)
	{
		
		// print 'S' if node is start node
		if (node->getID() == graph->getStartNode()->getID())
		{
			return 'S';
		}
		// print 'E' if node is end node
		else if (node->getID() == graph->getEndNode()->getID())
		{
			return 'E';
		}
		else 
		{
			// check for inclusion in shortest path
			Node* curr = graph->getEndNode();
			while (curr != graph->getStartNode())
			{
				if (node->getID() == curr->getID())
				{
					return 'o';
				}
				if (traceTable.find(curr) == traceTable.end())
				{
					break;
				}
				curr = traceTable.find(curr)->second.first;
			}

			// check for inclusion in closed list
			for (auto it = closed.begin(); it != closed.end(); it++)
			{
				if (node->getID() == (*it)->getID())
				{
					return ',';
				}
			}

			// check for inclusion in open list
			for (auto it = open.begin(); it != open.end(); it++)
			{
				if (node->getID() == (*it)->getID())
				{
					return '.';
				}
			}
		}

		return ' ';
	}
	map<Node*, pair<Node*, float>> traceTable; // This Node, <via That Node, cost>
	list<Node*> open;
	list<Node*> closed;
	bool endIsFound = false;
private:
	string name = "Dijkstra's Shortest Path Algorithm";
};

// Dijkstra's Algorithm but with a Euclidean heuristic
class AStar : public Dijkstra
{
public:
	float calculateHeuristic(Node* look)
	{
		// A* uses Euclidean Distance as the heuristic
		return sqrt(pow((graph->getEndNode()->getCoordinates().first - look->getCoordinates().first), 2) + pow((graph->getEndNode()->getCoordinates().second - look->getCoordinates().second), 2));
	}

	bool quitAfterEnd()
	{
		// A* can end early
		return true;
	}

	string getAlgorithmName()
	{
		return name;
	}
private:
	string name = "A*";
};

// My proposal. A*, but add (1 / outgoing edge count) to Euclidean distance.
class AStarEdgeCountHeuristic : public AStar
{
public:
	float calculateHeuristic(Node* look)
	{
		// Proposed modification to A*, where Euclidean Distance is added to the inverse of the number of outgoing edges
		return (sqrt(pow((graph->getEndNode()->getCoordinates().first - look->getCoordinates().first), 2) + pow((graph->getEndNode()->getCoordinates().second - look->getCoordinates().second), 2))) + (1.0 / look->getEdges().size());
	}

	string getAlgorithmName()
	{
		return name;
	}
private:
	string name = "A* Edge Count Heuristic";
};


int main()
{
	int width = 30;
	int height = 20;
	float density = .75;
	int seed = time(0);

	int numTrials = 10;
	string result = "null";
	int successCounter = 0;
	float benchmarkDensities[4] = { .75, .80, .85, .90 };
	int benchmarkSizes[4] = { 10, 40, 70, 100 };
	
	float currDiscovered[3] = { 0, 0, 0 };
	float currVisited[3] = { 0, 0, 0 };
	float currAvgTime[3] = { 0, 0, 0 };

	Graph graph1;
	bool generatedGraph = false;
	bool finished = false;
	int totalNodes = 0; // discovered when running Dijkstra's during a benchmark

	Dijkstra alg1;
	alg1.setGraph(&graph1);
	AStar alg2;
	alg2.setGraph(&graph1);
	AStarEdgeCountHeuristic alg3;
	alg3.setGraph(&graph1);

	string option = "";

	while (not finished)
	{
		cout << "%% Enter the number of an option: %%" << endl;
		cout << "1. Generate Graph" << endl;
		cout << "2. Run Algorithms" << endl;
		cout << "3. Benchmark" << endl;
		cout << "4. Quit" << endl;
		cout << "> ";

		cin >> option;
		cout << endl;

		if (option == "4") // Quit
		{
			cout << "Quitting..." << endl;
			finished = true;
		}
		else if (option == "3") // Benchmark
		{
			// do sizes of [10 x 10], [40 x 40], [70 x 70], [100 x 100]
			// with densities of .75, .80, .85, .90
			// seeds of time(0)
			// and numTrials trials for each
			
			cout << "Enter the number of trials to run for the benchmark: ";
			cin >> numTrials;
			cout << endl << endl;

			successCounter = 0;

			for (int i = 0; i < 4; i++) // sizes
			{
				width = benchmarkSizes[i];
				height = benchmarkSizes[i];
				cout << "\t[" << width << " x " << height << "]" << endl;

				for (int j = 0; j < 4; j++) // densities
				{
					density = benchmarkDensities[j];
					cout << "\t\tDensity: " << density * 100 << "%" << endl;

					// reset the data for each algorithm
					for (int k = 0; k < 3; k++)
					{
						currDiscovered[k] = 0;
						currVisited[k] = 0;
						currAvgTime[k] = 0;
					}
					result = "null";
					
					// use this configuration numTrials number of times with different seeds
					while (successCounter < numTrials) // run numTrials number of successful trials
					{
						cout << "\t\t\tTrial (" << successCounter + 1 << "/" << numTrials << ")" << endl;

						// set the seed to be used by each algorithm
						seed = time(0);

						// generate the grid
						graph1.clear();
						graph1.generateGrid(width, height, seed, density);

						// run the algorithms
						for (int k = 0; k < 3; k++) // algorithms
						{
							if (k == 0) // Dijkstra's
							{
								//cout << "% " << alg1.getAlgorithmName() << " %" << endl;
								result = alg1.run(numTrials, false);
							}
							else if (k == 1) // A*
							{
								//cout << "% " << alg2.getAlgorithmName() << " %" << endl;
								result = alg2.run(numTrials, false);
							}
							else // k == 2, A* Edge Count Heuristic
							{
								//cout << "% " << alg3.getAlgorithmName() << " %" << endl;
								result = alg3.run(numTrials, false);
							}

							if (result == "null") // end node is not found
							{
								break;
							}
							else // end node was found
							{
								// parse result
								// discovered,visited,averageTime

								//cout << "0 \"" << result << "\"" << endl;
								//cout << "1 \"" << result.substr(0, result.find(',')) << "\"" << endl;
								//cout << "2 \"" << result.substr(result.find(',')+1, result.find(',', 1)) << "\"" << endl;
								//cout << "3 \"" << result.substr(result.find(',', result.find(',')+1)+1) << "\"" << endl;

								currDiscovered[k] += stof(result.substr(0, result.find(',')));
								currVisited[k] += stof(result.substr(result.find(',') + 1, result.find(',', 1)));
								currAvgTime[k] += stof(result.substr(result.find(',', result.find(',') + 1) + 1));

								//if (k == 0) // Dijkstra's Algorithm visits every node except for the inaccessible ones
								//{
								//	totalNodes = stoi(result.substr(0, result.find(',')));
								//}

								// convert these into percentages


								//cout << "| " << result << endl;
							}
						}

						if (result != "null") // end node was found
						{
							successCounter++;
						}
					}
					// algorithm benchmark is done

					for (int l = 0; l < 3; l++)
					{
						currDiscovered[l] /= numTrials;
						currVisited[l] /= numTrials;
						currAvgTime[l] /= numTrials;
					}
					cout << "% " << alg1.getAlgorithmName() << " %" << endl;
					cout << "| " << currDiscovered[0] << ", " << currVisited[0] << ", " << currAvgTime[0] << endl;
					cout << "% " << alg2.getAlgorithmName() << " %" << endl;
					cout << "| " << currDiscovered[1] << ", " << currVisited[1] << ", " << currAvgTime[1] << endl;
					cout << "% " << alg3.getAlgorithmName() << " %" << endl;
					cout << "| " << currDiscovered[2] << ", " << currVisited[2] << ", " << currAvgTime[2] << endl;

					cout << endl << endl << endl;
					successCounter = 0;
				}
			}

			result = "null";
		}
		else if (option == "2") // Run Algorithms
		{
			if (generatedGraph)
			{
				cout << "Enter the number of trials to run: ";
				cin >> numTrials;
				cout << endl << endl;

				// test Dijkstra's Algorithm
				alg1.run(numTrials, true);

				// test A*
				alg2.run(numTrials, true);

				// test A* Edge Count Heuristic, which prefers open areas
				alg3.run(numTrials, true);
			}
			else
			{
				cout << "Please generate a graph first." << endl;
			}
			
		}
		else if (option == "1") // Generate Graph
		{
			cout << "Enter the width of the graph: ";
			cin >> width;

			cout << "Enter the height of the graph: ";
			cin >> height;

			cout << "Enter the density from 0 to 1: ";
			cin >> density;

			cout << "Enter the seed, or \"time\" for the current system time: ";
			cin >> option;
			if (option == "time")
			{
				seed = time(0);
			}
			else
			{
				seed = stoi(option);
			}

			// if a graph has already been generated, clear it
			if (generatedGraph)
			{
				graph1.clear();
			}

			auto begin = chrono::high_resolution_clock::now();
			graph1.generateGrid(width, height, seed, density);
			auto end = chrono::high_resolution_clock::now();
			generatedGraph = true;

			auto duration = chrono::duration_cast<chrono::microseconds>(end - begin);
			cout << "It took " << duration.count() << " microseconds to generate the grid." << endl << endl;

			graph1.draw();
			cout << endl << endl;
		}
		cout << endl;
	}
	return 0;
}