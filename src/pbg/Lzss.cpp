#include "pbg/Lzss.hpp"

namespace th095
{
Lzss::TreeNode Lzss::m_Tree[LZSS_DICTSIZE + 1];

// FUNCTION: TH095 0x00456580; TH08 0x00474450 is the source-shape oracle.
void Lzss::InitTree(i32 root)
{
    m_Tree[LZSS_DICTSIZE].right = root;
    m_Tree[root].parent = LZSS_DICTSIZE;
    m_Tree[root].right = 0;
    m_Tree[root].left = 0;
}

// FUNCTION: TH095 0x004565D0; TH08 0x004744A0 is the source-shape oracle.
void Lzss::InitEncoderState()
{
    i32 i;

    for (i = 0; i < LZSS_DICTSIZE; i++)
    {
        g_LzssDictionary[i] = 0;
    }
    for (i = 0; i < LZSS_DICTSIZE + 1; i++)
    {
        m_Tree[i].parent = 0;
        m_Tree[i].left = 0;
        m_Tree[i].right = 0;
    }
}

// FUNCTION: TH095 0x00456650; TH08 0x00474520 is the source-shape oracle.
i32 Lzss::AddString(i32 newNode, i32 *matchPosition)
{
    i32 delta;
    i32 bytes;
    i32 test;
    i32 *child;
    i32 i;

    if (newNode == 0)
        return 0;

    test = m_Tree[LZSS_DICTSIZE].right;
    bytes = 0;
    for (;;)
    {
        for (i = 0; i < LZSS_LOOKAHEAD_MAX; i++)
        {
            delta =
                g_LzssDictionary[LZSS_DICTPOS_MOD(newNode, i)] -
                g_LzssDictionary[LZSS_DICTPOS_MOD(test, i)];
            if (delta != 0)
                break;
        }

        if (i >= bytes)
        {
            bytes = i;
            *matchPosition = test;
            if (bytes >= LZSS_LOOKAHEAD_MAX)
            {
                ReplaceNode(test, newNode);
                return bytes;
            }
        }

        if (delta >= 0)
            child = &m_Tree[test].right;
        else
            child = &m_Tree[test].left;

        if (*child == 0)
        {
            *child = newNode;
            m_Tree[newNode].parent = test;
            m_Tree[newNode].right = 0;
            m_Tree[newNode].left = 0;
            return bytes;
        }

        test = *child;
    }
}

// FUNCTION: TH095 0x00456770; TH08 0x00474640 is the source-shape oracle.
void Lzss::DeleteString(i32 p)
{
    if (m_Tree[p].parent == 0)
    {
        return;
    }
    if (m_Tree[p].right == 0)
    {
        ContractNode(p, m_Tree[p].left);
    }
    else if (m_Tree[p].left == 0)
    {
        ContractNode(p, m_Tree[p].right);
    }
    else
    {
        i32 replacement = FindNextNode(p);
        DeleteString(replacement);
        ReplaceNode(p, replacement);
    }
}

// FUNCTION: TH095 0x00456800; TH08 0x004746D0 is the source-shape oracle.
void Lzss::ContractNode(i32 oldNode, i32 newNode)
{
    m_Tree[newNode].parent = m_Tree[oldNode].parent;

    if (m_Tree[m_Tree[oldNode].parent].right == oldNode)
    {
        m_Tree[m_Tree[oldNode].parent].right = newNode;
    }
    else
    {
        m_Tree[m_Tree[oldNode].parent].left = newNode;
    }
    m_Tree[oldNode].parent = 0;
}

// FUNCTION: TH095 0x00456890; TH08 0x00474760 is the source-shape oracle.
void Lzss::ReplaceNode(i32 oldNode, i32 newNode)
{
    i32 parent = m_Tree[oldNode].parent;

    if (m_Tree[parent].left == oldNode)
    {
        m_Tree[parent].left = newNode;
    }
    else
    {
        m_Tree[parent].right = newNode;
    }
    m_Tree[newNode] = m_Tree[oldNode];
    m_Tree[m_Tree[newNode].left].parent = newNode;
    m_Tree[m_Tree[newNode].right].parent = newNode;
    m_Tree[oldNode].parent = 0;
}

// FUNCTION: TH095 0x00456950; TH08 0x00474820 is the source-shape oracle.
i32 Lzss::FindNextNode(i32 node)
{
    i32 next = m_Tree[node].left;

    while (m_Tree[next].right != 0)
    {
        next = m_Tree[next].right;
    }
    return next;
}

} // namespace th095
