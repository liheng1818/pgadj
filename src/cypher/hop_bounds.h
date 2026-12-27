/* No syntactic dependency on hop count or benchmark labels. */
static int
bound_int(Node *n)
{
    PGADJ_CHECK_BOUND(n && IsA(n,A_Const) && !((A_Const *)n)->isnull &&
            IsA(&((A_Const *)n)->val,Integer),"pgadj: expected bounded integer hop count");
    return intVal(&((A_Const *)n)->val);
}
