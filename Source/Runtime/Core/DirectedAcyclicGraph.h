#pragma once

#include "Core/ObjectID.h"

class DirectedAcyclicGraph
{
public:
	using NodeID = ObjectID<class Node>;
	using EdgeID = ObjectID<class Edge>;

	class Node
	{
	public:
		Node(NodeID ID)
			: ID(ID)
		{
		}

		void ConnectInputEdge(const EdgeID& ID)
		{
			assert(std::find(InputEdges.begin(), InputEdges.end(), ID) == InputEdges.end());
			InputEdges.push_back(ID);
		}

		void ConnectOutputEdge(const EdgeID& ID)
		{
			assert(std::find(OutputEdges.begin(), OutputEdges.end(), ID) == OutputEdges.end());
			OutputEdges.push_back(ID);
		}

		void RemoveEdge(const EdgeID& ID)
		{
			auto EdgeIt = std::find(InputEdges.begin(), InputEdges.end(), ID);
			if (EdgeIt != InputEdges.end())
			{
				InputEdges.erase(EdgeIt);
			}

			EdgeIt = std::find(OutputEdges.begin(), OutputEdges.end(), ID);
			if (EdgeIt != OutputEdges.end())
			{
				OutputEdges.erase(EdgeIt);
			}
		}

		const std::vector<EdgeID>& GetInputEdges() const { return InputEdges; }
		const std::vector<EdgeID>& GetOutputEdges() const { return OutputEdges; }

		NodeID GetID() const { return ID; }

		template<class Archive>
		void serialize(Archive& Ar)
		{
			Ar(
				CEREAL_NVP(InputEdges),
				CEREAL_NVP(OutputEdges),
				CEREAL_NVP(ID)
			);
		}
	protected:
	private:
		std::vector<EdgeID> InputEdges;
		std::vector<EdgeID> OutputEdges;
		NodeID ID;
	};

	class Edge
	{
	public:
		Edge(EdgeID ID, const NodeID& SrcNode, const NodeID& DstNode)
			: ID(ID)
			, SrcNode(SrcNode)
			, DstNode(DstNode)
		{
		}

		NodeID GetSourceNode() const { return SrcNode; }
		NodeID GetDestinationNode() const { return DstNode; }

		EdgeID GetID() const { return ID; }

		template<class Archive>
		void serialize(Archive& Ar)
		{
			Ar(
				CEREAL_NVP(SrcNode),
				CEREAL_NVP(DstNode),
				CEREAL_NVP(ID)
			);
		}
	protected:
	private:
		NodeID SrcNode;
		NodeID DstNode;
		EdgeID ID;
	};

	bool IsNodeExists(const NodeID& ID) const { return Nodes.find(ID) != Nodes.end(); }
	bool IsEdgeExists(const EdgeID& ID) const { return Edges.find(ID) != Edges.end(); }

	const Node* GetNode(const NodeID& ID) const
	{
		auto It = Nodes.find(ID);
		if (It != Nodes.end())
		{
			return &It->second;
		}

		return nullptr;
	}

	const Edge* GetEdge(const EdgeID& ID) const
	{
		auto It = Edges.find(ID);
		if (It != Edges.end())
		{
			return &It->second;
		}

		return nullptr;
	}

	NodeID AddNode()
	{
		auto ID = NodeID(NextNodeID++);
		Nodes.insert(std::make_pair(ID, Node(ID)));
		return ID;
	}

	std::vector<EdgeID> RemoveNode(const NodeID& ID)
	{
		std::vector<EdgeID> EdgesToRemove;

		if (auto Node = GetNode(ID))
		{
			EdgesToRemove.insert(EdgesToRemove.end(), Node->GetInputEdges().begin(), Node->GetInputEdges().end());
			EdgesToRemove.insert(EdgesToRemove.end(), Node->GetOutputEdges().begin(), Node->GetOutputEdges().end());

			for (auto& EdgeID : EdgesToRemove)
			{
				Edges.erase(EdgeID);
			}

			Nodes.erase(ID);
		}

		return EdgesToRemove;
	}

	EdgeID AddEdge(const NodeID& SrcNode, const NodeID& DstNode)
	{
		if (IsNodeExists(SrcNode) && IsNodeExists(DstNode))
		{
			auto ID = EdgeID(NextEdgeID++);
			Nodes.at(SrcNode).ConnectOutputEdge(ID);
			Nodes.at(DstNode).ConnectInputEdge(ID);
			Edges.insert(std::make_pair(ID, Edge(ID, SrcNode, DstNode)));

			return ID;
		}

		return EdgeID();
	}

	void RemoveEdge(const EdgeID& ID)
	{
		if (auto Edge = GetEdge(ID))
		{
			Nodes.at(Edge->GetSourceNode()).RemoveEdge(ID);
			Nodes.at(Edge->GetDestinationNode()).RemoveEdge(ID);

			Edges.erase(ID);
		}
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Nodes),
			CEREAL_NVP(Edges)
		);
	}
protected:
private:
	NodeID::IndexType NextNodeID = 0u;
	EdgeID::IndexType NextEdgeID = 0u;

	std::unordered_map<NodeID, Node> Nodes;
	std::unordered_map<EdgeID, Edge> Edges;
};

