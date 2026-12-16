#pragma once

#include "Core/Math/Matrix.h"

template<class T>
class Octree
{
public:
	using NodeIndex = uint32_t;
	static constexpr NullIndex = std::numeric_limits<NodeIndex>::max();

	class ElementID
	{
	public:
		template<class T>
		friend class Octree;

		ElementID() = default;

		bool IsValid() const { return NodeIndex != NullIndex; }
		NodeIndex GetNodeIndex() const { return NodeIndex; }
	private:
		ElementID(NodeIndex InNodeIndex, uint32_t InElementIndex)
			: NodeIndex(InNodeIndex)
			, ElementIndex(InElementIndex)
		{
		}

		NodeIndex NodeIndex = NullIndex;
		uint32_t ElementIndex = std::numeric_limits<uint32_t>::max();
	};

	size_t GetNumNodes() const { return Nodes.size(); }

	void AddElement(const T& Element)
	{
		ElementList TempElements;
	}

	void RemoveElement(ElementID InElementID)
	{
	}
private:
	using ElementList = std::vector<T>;
	struct Node
	{
		NodeIndex ChildNodes = NullIndex;
		uint32_t NumElements = 0u;

		bool IsLeaf() const { return ChildNodes == NullIndex; }
	};

	std::vector<Node> Nodes;
	std::vector<ElementList> Elements;
	std::vector<NodeIndex> ParentLinks;
};
