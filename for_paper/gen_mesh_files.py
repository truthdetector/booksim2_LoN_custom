
x_dim, y_dim = 4, 4
n_nodes = x_dim*y_dim



def xy_to_r(x,y):
    return x + y*x_dim

def r_to_xy(r):
    x = r % x_dim
    y = r // x_dim
    return x,y

# Topology

n_conns = 0
adj_mat = [[0 for _ in range(n_nodes)] for __ in range(n_nodes)]
for i in range(n_nodes):
    i_x, i_y = r_to_xy(i)

    if i_x > 0:
        targ = xy_to_r(i_x-1,i_y)
        adj_mat[i][targ] = 1
        n_conns += 1
    if i_x < x_dim-1:
        targ = xy_to_r(i_x+1,i_y)
        adj_mat[i][targ] = 1
        n_conns += 1
    if i_y > 0:
        targ = xy_to_r(i_x,i_y-1)
        adj_mat[i][targ] = 1
        n_conns += 1
    if i_y < y_dim-1:
        targ = xy_to_r(i_x,i_y+1)
        adj_mat[i][targ] = 1
        n_conns += 1

for i, i_conns in enumerate(adj_mat):
    print(f"{i:02} <->",end=" ")
    for j, conn in enumerate(i_conns):
        if conn > 0:
            print(f"{j:02}",end=", ")
    print()

input(f"n_conns = {n_conns} => avg radix = {n_conns/n_nodes}")

def output_an_adj_mat(adj_mat, out_path, assert_binary=False):

    n_routers = len(adj_mat)

    out_lines = []
    for sr in range(n_routers):
        this_line = []
        for dr in range(n_routers):
            val = adj_mat[sr][dr]
            if assert_binary:
                val = min(1, round(val))
            this_line.append(f"{val} ")

        this_line.append("\n")
        out_lines.append(this_line)

    with open(out_path, 'w+') as of:
        for line_list in out_lines:
            of.write("".join(line_list))

    print(f"Wrote out adj mat to {out_path}")

out_name = f"mesh_{x_dim}x{y_dim}.map"

output_an_adj_mat(adj_mat, out_name)

def output_coords(coords, out_name):

    with open(out_name,'w+') as of:
        for coord in coords:
            line = []
            for d in coord:
                line.append(str(d))
            of.write(" ".join(line) + '\n')

coords = [r_to_xy(r) for r in range(n_nodes)]
output_coords(coords,f"mesh_{x_dim}x{y_dim}.coords")

# DOR

paths_twod = [[None for _ in range(n_nodes)] for __ in range(n_nodes)]
for s in range(n_nodes):
    for d in range(n_nodes):
        if s==d:
            paths_twod[s][d] = [s]
            continue

        s_x, s_y = r_to_xy(s)
        d_x, d_y = r_to_xy(d)

        path = [s]
        # x
        cur_x = s_x
        cur_y = s_y
        while cur_x != d_x:
            if cur_x < d_x:
                cur_x += 1
            else:
                cur_x -= 1
            cur = xy_to_r(cur_x, cur_y)
            path.append(cur)
        while cur_y != d_y:
            if cur_y < d_y:
                cur_y += 1
            else:
                cur_y -= 1
            cur = xy_to_r(cur_x, cur_y)
            path.append(cur)

        print(f"path {s}->{d} = {path}")
        paths_twod[s][d] = path

flat_paths = []
for s in range(n_nodes):
    for d in range(n_nodes):
        flat_paths.append(paths_twod[s][d])


def construct_list_of_nr_maps(path_list):


        print(f'constructing nr map for # routers {n_nodes}')

        # flatten first dimension
        # 400 x 20
        # default next router is -1 (illegal connection flag)
        nr_map_list = [ [-1 for col in range(n_nodes)] for row in range(n_nodes**2)]

        next_hop = {i: { } for i in range(n_nodes) }
        reverse_list = {}
        for i in range(n_nodes):
            for j in range(n_nodes):
                next_hop[i].update({j : -1})

        for path in path_list:
            path_src = path[0]
            path_dest = path[-1]

            n_hops = len(path) - 1

            # print(f'path {path_src}->..->{path_dest} = {path}')

            for i in range(n_hops):
                hop_src = path[i]
                hop_dest = path[i+1]


                # if you are the ith src of this hop,
                #   you are the ith block of 2D next router matrices
                #   blocks of size n_nodes (number routers)

                which_block = hop_src*n_nodes

                # you are looking at the entry of src and dest of the
                #   pkt
                #   the value is the next router or dest of this hop

                which_row = which_block + path_src
                which_col = path_dest

                next_router_val = hop_dest

                # print(f'row {which_row}, col {which_col} = {next_router_val}')

                nr_map_list[which_row][which_col] = next_router_val


                if next_hop[hop_src][path_dest] == -1:
                    next_hop[hop_src][path_dest] = next_router_val
                    # print(f'now, next_hop[path_dest] = next_hop[{hop_src}][{path_dest}] = {next_hop[hop_src][path_dest]}')
                # elif next_hop[hop_src][path_dest] != next_router_val:
                #     print(f'next_hop[path_dest]  = {next_hop[hop_src][path_dest] }')
                #     print(f'next_router_val = {next_router_val}')
                #     input(f'Error with common dest of destination {path_dest}, current {hop_src}, and this path {path}')
                # else:
                #     print(f'Match for dest {path_dest}')

        return nr_map_list

# helper
def output_nr_map( base_file_name, nrl):
    full_name = f'{base_file_name}.nrl'

    with open(full_name, 'w+') as of:
        of.write(base_file_name + '\n')
        for i,path in enumerate(nrl):
            of.write(f'{path}\n')

    print(f'Wrote to {full_name}')


nrl = construct_list_of_nr_maps(flat_paths)

raw_name = f"mesh_{x_dim}x{y_dim}_dor"

output_nr_map(raw_name, nrl)
