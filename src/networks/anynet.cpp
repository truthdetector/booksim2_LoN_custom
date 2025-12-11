// $Id$

/*
 Copyright (c) 2007-2015, Trustees of The Leland Stanford Junior University
 All rights reserved.

 Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions are met:

 Redistributions of source code must retain the above copyright notice, this 
 list of conditions and the following disclaimer.
 Redistributions in binary form must reproduce the above copyright notice, this
 list of conditions and the following disclaimer in the documentation and/or
 other materials provided with the distribution.

 THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE 
 DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
 ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

/*anynet
 *
 *Network setup file format
 *example 1:
 *router 0 router 1 15 router 2
 *
 *Router 0 is connect to router 1 with a 15-cycle channel, and router 0 is connected to
 * router 2 with a 1-cycle channel, the channels latency are unidirectional, so channel 
 * from router 1 back to router 0 is only single-cycle because it was not specified
 *
 *example 2:
 *router 0 node 0 node 1 5 node 2 5
 *
 *Router 0 is directly connected to node 0-2. Channel latency is 5cycles for 1 and 2. In 
 * this case the latency specification is bidirectional, the injeciton and ejection lat
 * for node 1 and 2 are 5-cycle
 *
 *other notes:
 *
 *Router and node numbers must be sequential starting with 0
 *Credit channel latency follows the channel latency, even though it travels in revse
 * direction this might not be desired
 *
 */

#include "anynet.hpp"
#include <fstream>
#include <sstream>
#include <limits>
#include <algorithm>
//this is a hack, I can't easily get the routing talbe out of the network
map<int, int>* global_routing_table;

//Lon Globals
vector<vector<int> > * global_vn_table = NULL;
vector<vector<int> > * global_nrl_table = NULL;
vector<map<int, map<int, pair<int,int> > > > * global_router_list = NULL;

AnyNet::AnyNet( const Configuration &config, const string & name )
  :  Network( config, name ){

  router_list.resize(2);
  _ComputeSize( config );
  _Alloc( );
  _BuildNet( config );
}

AnyNet::~AnyNet(){
  for(int i = 0; i < 2; ++i) {
    for(map<int, map<int, pair<int,int> > >::iterator iter = router_list[i].begin();
	iter != router_list[i].end();
	++iter) {
      iter->second.clear();
    }
  }
}

//NEW LON STUFF:
void AnyNet::_ParseNRLFile( string const & filename ) {
  ifstream nrl_in(filename.c_str());
  if (!nrl_in.is_open()) {
    cout << "AnyNet: cannot open nrl file " << filename << endl;
    exit(-1);
  }

  string line;
  int expected_rows = _size * _size;
  int row_idx = 0;

  nrl_table.resize(expected_rows);

  while (getline(nrl_in, line)) {
    if (line.empty()) continue;

    // --- NEW: Heuristic to skip header lines ---
    // If the line starts with a letter, assume it's a header and skip it.
    if (isalpha(line[0])) {
        cout << "AnyNet: Skipping header line: " << line << endl;
        continue;
    }

    // --- NEW: Clean the line (remove brackets and commas) ---
    // Replace '[' ']' and ',' with spaces
    for (size_t i = 0; i < line.length(); ++i) {
        if (line[i] == '[' || line[i] == ']' || line[i] == ',') {
            line[i] = ' ';
        }
    }

    stringstream ss(line);
    int val;
    vector<int> row_data;
    
    // Read all integers from the cleaned line
    while (ss >> val) {
      row_data.push_back(val);
    }
    
    // If the line was empty after cleaning (e.g., just "[]"), skip it
    if (row_data.empty()) continue;

    // Verify column count
    if (row_data.size() != (size_t)_size) {
        cout << "AnyNet: NRL row " << row_idx << " has wrong column count." << endl;
        cout << "        Expected: " << _size << ", Found: " << row_data.size() << endl;
        cout << "        Line content: " << line << endl;
        exit(-1);
    }
    
    // Store the row
    nrl_table[row_idx] = row_data;
    row_idx++;
  }
  
  if (row_idx != expected_rows) {
      cout << "AnyNet: NRL file has fewer rows than expected. Parsed " 
           << row_idx << " rows, but expected " << expected_rows << " (" << _size << "*" << _size << ")." << endl;
      exit(-1);
  }
  
  cout << "AnyNet: NRL File loaded successfully." << endl;
}
void AnyNet::_ParseVNFile( string const & filename ) {
  ifstream vn_in(filename.c_str());
  if (!vn_in.is_open()) {
    cout << "AnyNet: cannot open vn file " << filename << endl;
    exit(-1);
  }

  string line;
  int row_idx = 0;

  // We assume the network size (_size) is already set by _ParseMapFile
  vn_table.resize(_size);

  while (getline(vn_in, line)) {
    if (line.empty()) continue;
    if (row_idx >= _size) {
        cout << "AnyNet: VN file has more rows than the network size!" << endl;
        exit(-1);
    }

    stringstream ss(line);
    int val;
    while (ss >> val) {
      vn_table[row_idx].push_back(val);
    }
    
    // Validation
    if (vn_table[row_idx].size() != (size_t)_size) {
        cout << "AnyNet: VN file row " << row_idx << " size mismatch." << endl;
        exit(-1);
    }
    row_idx++;
  }
  
  if (row_idx != _size) {
      cout << "AnyNet: VN file has fewer rows than network size." << endl;
      exit(-1);
  }
  
  cout << "AnyNet: VN File loaded successfully." << endl;
}
void AnyNet::_ParseMapFile( string const & filename ) {
  ifstream map_in(filename.c_str());
  if (!map_in.is_open()) {
    cout << "AnyNet: cannot open map file " << filename << endl;
    exit(-1);
  }

  vector<vector<int> > adj_matrix;
  string line;
  
  // 1. Read the matrix into a temporary 2D vector
  while (getline(map_in, line)) {
    if (line.empty()) continue;
    stringstream ss(line);
    vector<int> row;
    int val;
    while (ss >> val) {
      row.push_back(val);
    }
    if (!row.empty()) {
      adj_matrix.push_back(row);
    }
  }

  int num_routers = adj_matrix.size();
  if (num_routers == 0) {
    cout << "AnyNet: Map file is empty!" << endl;
    exit(-1);
  }

  // Verify the matrix is square
  for (size_t i = 0; i < adj_matrix.size(); ++i) {
    if (adj_matrix[i].size() != (size_t)num_routers) {
      cout << "AnyNet: Adjacency matrix is not square at row " << i << endl;
      exit(-1);
    }
  }

  // 2. Populate BookSim's internal structures
  // router_list[0] = Node connections, router_list[1] = Router connections
  // We assume 1 Node per Router (Identity Mapping)
  
  for(int r = 0; r < num_routers; ++r) {
    // Initialize the maps for this router
    router_list[0][r] = map<int, pair<int, int> >();
    router_list[1][r] = map<int, pair<int, int> >();

    // A. Create the Compute Node <-> Router connection
    // Node ID 'r' connects to Router ID 'r'
    node_list[r] = r; 
    // pair(-1, 1) means: port (assigned later), latency 1
    router_list[0][r][r] = pair<int, int>(-1, 1); 

    // B. Create Router <-> Router connections from Matrix
    for(int c = 0; c < num_routers; ++c) {
      if (adj_matrix[r][c] > 0) {
        // There is a link from Router r to Router c
        // We use latency = 1 cycle by default for matrix links
        router_list[1][r][c] = pair<int, int>(-1, 1);
      }
    }
  }
}

void AnyNet::_ComputeSize( const Configuration &config ){
  
  // 1. Check if the user provided a map file (Adjacency Matrix)
  string map_filename = config.GetStr( "map_file" );
  
  //Check for map file
  if ( map_filename != "" ) {
    _ParseMapFile( map_filename );
    _size = router_list[1].size();
  } 
  // 2. If no map file, look for the standard network file
  else {
    file_name = config.GetStr("network_file");
    if(file_name==""){
      cout<<"No network file name provided"<<endl;
      exit(-1);
    }
    readFile();
  }
  //Check for VN file
  string vn_filename = config.GetStr( "vn_file" );
  if ( vn_filename != "" ) {
      _ParseVNFile( vn_filename );
      // Link the global pointer to our class member
      global_vn_table = &vn_table; 
  }
  // Check for NRL file
  string nrl_filename = config.GetStr( "nrl_file" );
  if ( nrl_filename != "" ) {
      _ParseNRLFile( nrl_filename );
      global_nrl_table = &nrl_table; 
  }

  // --- The rest of this function remains exactly the same ---
  _channels =0;
  cout<<"========================Network File Parsed=================\n";
  cout<<"******************node listing**********************\n";
  map<int,  int >::iterator iter;
  for(iter = node_list.begin(); iter!=node_list.end(); iter++){
    cout<<"Node "<<iter->first;
    cout<<"\tRouter "<<iter->second<<endl;
  }

  map<int,   map<int, pair<int,int> > >::iterator iter3;
  cout<<"\n****************router to node listing*************\n";
  for(iter3 = router_list[0].begin(); iter3!=router_list[0].end(); iter3++){
    cout<<"Router "<<iter3->first<<endl;
    map<int, pair<int,int> >::iterator iter2;
    for(iter2 = iter3->second.begin(); 
  iter2!=iter3->second.end(); 
  iter2++){
      cout<<"\t Node "<<iter2->first<<" lat "<<iter2->second.second<<endl;
    }
  }

  cout<<"\n*****************router to router listing************\n";
  for(iter3 = router_list[1].begin(); iter3!=router_list[1].end(); iter3++){
    cout<<"Router "<<iter3->first<<endl;
    map<int, pair<int,int> >::iterator iter2;
    if(iter3->second.size() == 0){
      cout<<"Caution Router "<<iter3->first
    <<" is not connected to any other Router\n"<<endl;
    }
    for(iter2 = iter3->second.begin(); 
  iter2!=iter3->second.end(); 
  iter2++){
      cout<<"\t Router "<<iter2->first<<" lat "<<iter2->second.second<<endl;
      _channels++;
    }
  }

  _size = router_list[1].size();
  _nodes = node_list.size();
}
// void AnyNet::_ComputeSize( const Configuration &config ){
//   file_name = config.GetStr("network_file");
//   if(file_name==""){
//     cout<<"No network file name provided"<<endl;
//     exit(-1);
//   }
//   //parse the network description file
//   readFile();

//   _channels =0;
//   cout<<"========================Network File Parsed=================\n";
//   cout<<"******************node listing**********************\n";
//   map<int,  int >::iterator iter;
//   for(iter = node_list.begin(); iter!=node_list.end(); iter++){
//     cout<<"Node "<<iter->first;
//     cout<<"\tRouter "<<iter->second<<endl;
//   }

//   map<int,   map<int, pair<int,int> > >::iterator iter3;
//   cout<<"\n****************router to node listing*************\n";
//   for(iter3 = router_list[0].begin(); iter3!=router_list[0].end(); iter3++){
//     cout<<"Router "<<iter3->first<<endl;
//     map<int, pair<int,int> >::iterator iter2;
//     for(iter2 = iter3->second.begin(); 
// 	iter2!=iter3->second.end(); 
// 	iter2++){
//       cout<<"\t Node "<<iter2->first<<" lat "<<iter2->second.second<<endl;
//     }
//   }

//   cout<<"\n*****************router to router listing************\n";
//   for(iter3 = router_list[1].begin(); iter3!=router_list[1].end(); iter3++){
//     cout<<"Router "<<iter3->first<<endl;
//     map<int, pair<int,int> >::iterator iter2;
//     if(iter3->second.size() == 0){
//       cout<<"Caution Router "<<iter3->first
// 	  <<" is not connected to any other Router\n"<<endl;
//     }
//     for(iter2 = iter3->second.begin(); 
// 	iter2!=iter3->second.end(); 
// 	iter2++){
//       cout<<"\t Router "<<iter2->first<<" lat "<<iter2->second.second<<endl;
//       _channels++;
//     }
//   }

//   _size = router_list[1].size();
//   _nodes = node_list.size();

// }



void AnyNet::_BuildNet( const Configuration &config ){
  

  //I need to keep track the output ports for each router during build
  int * outport = (int*)malloc(sizeof(int)*_size);
  for(int i = 0; i<_size; i++){outport[i] = 0;}

  cout<<"==========================Node to Router =====================\n";
  //adding the injection/ejection chanenls first
  map<int,   map<int, pair<int,int> > >::iterator niter;
  for(niter = router_list[0].begin(); niter!=router_list[0].end(); niter++){
    map<int,   map<int, pair<int,int> > >::iterator riter = router_list[1].find(niter->first);
    //calculate radix
    int radix = niter->second.size()+riter->second.size();
    int node = niter->first;
    cout<<"router "<<node<<" radix "<<radix<<endl;
    //decalre the routers 
    ostringstream router_name;
    router_name << "router";
    router_name << "_" <<  node ;
    _routers[node] = Router::NewRouter( config, this, router_name.str( ), 
    					node, radix, radix );
    _timed_modules.push_back(_routers[node]);
    //add injeciton ejection channels
    map<int, pair<int,int> >::iterator nniter;
    for(nniter = niter->second.begin();nniter!=niter->second.end(); nniter++){
      int link = nniter->first;
      //add the outport port assined to the map
      (niter->second)[link].first = outport[node];
      outport[node]++;
      cout<<"\t connected to node "<<link<<" at outport "<<nniter->second.first
	  <<" lat "<<nniter->second.second<<endl;
      _inject[link]->SetLatency(nniter->second.second);
      _inject_cred[link]->SetLatency(nniter->second.second);
      _eject[link]->SetLatency(nniter->second.second);
      _eject_cred[link]->SetLatency(nniter->second.second);

      _routers[node]->AddInputChannel( _inject[link], _inject_cred[link] );
      _routers[node]->AddOutputChannel( _eject[link], _eject_cred[link] );
    }

  }

  cout<<"==========================Router to Router =====================\n";
  //add inter router channels
  //since there is no way to systematically number the channels we just start from 0
  //the map, is a mapping of output->input
  int channel_count = 0; 
  for(niter = router_list[0].begin(); niter!=router_list[0].end(); niter++){
    map<int,   map<int, pair<int,int> > >::iterator riter = router_list[1].find(niter->first);
    int node = niter->first;
    map<int, pair<int,int> >::iterator rriter;
    cout<<"router "<<node<<endl;
    for(rriter = riter->second.begin();rriter!=riter->second.end(); rriter++){
      int other_node = rriter->first;
      int link = channel_count;
      //add the outport port assined to the map
      (riter->second)[other_node].first = outport[node];
      outport[node]++;
      cout<<"\t connected to router "<<other_node<<" using link "<<link
	  <<" at outport "<<rriter->second.first
	  <<" lat "<<rriter->second.second<<endl;

      _chan[link]->SetLatency(rriter->second.second);
      _chan_cred[link]->SetLatency(rriter->second.second);

      _routers[node]->AddOutputChannel( _chan[link], _chan_cred[link] );
      _routers[other_node]->AddInputChannel( _chan[link], _chan_cred[link]);
      channel_count++;
    }
  }
  global_router_list = &router_list;

  cout << "DEBUG: AnyNet construction complete. Global pointers set." << endl;
  buildRoutingTable();

}


void AnyNet::RegisterRoutingFunctions() {
  gRoutingFunctionMap["min_anynet"] = &min_anynet;
}

//editted for LoN
// Corrected min_anynet for AnyNet + NRL
void min_anynet( const Router *r, const Flit *f, int in_channel, 
     OutputSet *outputs, bool inject ){
  
  int cur_router;
  int out_port = -1;
  int dest = f->dest;
  int src  = f->src;

  if ( r != NULL ) {
      cur_router = r->GetID();
  } else {
      // If injecting, r is NULL. We are at the source node.
      // Assuming 1:1 mapping (Node X connects to Router X)
      cur_router = src;
      
      // If you had a complex mapping, you would need to look it up in node_list here
      // but for your map file, this is correct.
  }

  if ( inject ) {
      // Injection: The packet is moving from Node -> Router.
      // We don't need to look up next_router here because the only place to go is "into the router".
      // We leave out_port as -1, and BookSim's TrafficManager handles the injection link.
      out_port = -1; 
  }
  else if ( global_nrl_table != NULL ) {
      int N = (*global_nrl_table)[0].size(); 
      int row_index = (cur_router * N) + src;
      
      assert(row_index < (int)global_nrl_table->size());
      
      int next_router = (*global_nrl_table)[row_index][dest];
      
      // CASE 1: Transmit to Next Router
      if ( next_router != -1 ) {
            if ( (*global_router_list)[1][cur_router].count(next_router) > 0 ) {
                out_port = (*global_router_list)[1][cur_router][next_router].first;
            } else {
                cout << "Error: NRL requests hop R" << cur_router << "->R" << next_router << " (No Link)" << endl;
                assert(false);
            }
      } 
      // CASE 2: Arrived at Destination (Ejection)
      else {
            if ( (*global_router_list)[0][cur_router].count(dest) > 0 ) {
                out_port = (*global_router_list)[0][cur_router][dest].first;
            } else {
                cout << "Error: Packet at R" << cur_router << " for Dest Node " << dest << " (No Link)" << endl;
                assert(false);
            }
      }
  }
  // Fallback
  else {
      assert(global_routing_table[cur_router].count(dest)!=0);
      out_port = global_routing_table[cur_router][dest];
  }

  // ==========================================
  // 3. FLOW CONTROL LOGIC
  // ==========================================
  int vcBegin = 0, vcEnd = gNumVCs-1;

  if ( global_vn_table != NULL ) {
      int assigned_vc = (*global_vn_table)[src][dest];
      vcBegin = assigned_vc;
      vcEnd   = assigned_vc;
  } 
  else {
      if ( f->type == Flit::READ_REQUEST ) {
        vcBegin = gReadReqBeginVC;
        vcEnd   = gReadReqEndVC;
      } else if ( f->type == Flit::WRITE_REQUEST ) {
        vcBegin = gWriteReqBeginVC;
        vcEnd   = gWriteReqEndVC;
      } else if ( f->type ==  Flit::READ_REPLY ) {
        vcBegin = gReadReplyBeginVC;
        vcEnd   = gReadReplyEndVC;
      } else if ( f->type ==  Flit::WRITE_REPLY ) {
        vcBegin = gWriteReplyBeginVC;
        vcEnd   = gWriteReplyEndVC;
      }
  }

  //verification of implementation print statements
  // if (!inject) {
  //     cout << "VERIFY: Packet at Router " << cur_router 
  //          << " | Src " << src << " -> Dest " << dest
  //          << " | Decision: Output Port " << out_port 
  //          << " (from NRL) | VC Range " << vcBegin << "-" << vcEnd 
  //          << " (from VN)" << endl;
  // }

  outputs->Clear( );
  outputs->AddRange( out_port , vcBegin, vcEnd );
}

void AnyNet::buildRoutingTable(){
  cout << "========================== Routing table (From NRL) =====================\n";  
  
  if (global_nrl_table == NULL) {
      cout << "Error: buildRoutingTable called but no NRL table loaded!" << endl;
      return; 
  }

  // Resize the legacy table to match the network size
  routing_table.resize(_size);
  int N = _size;

  for(int src = 0; src < _size; src++) {
      for(int dest = 0; dest < _size; dest++) {
          
          if (src == dest) continue;

          // 1. Get Next Router from NRL
          int row_index = (src * N) + src; // Note: NRL row logic usually (Current*N + Src)
          // Wait! The NRL file structure is: Row = (Current Router * N) + Source Node
          // If we are at Source Router 'src', and the packet originated at 'src', 
          // the row index is (src * N) + src.
          
          int next_router = (*global_nrl_table)[(src * N) + src][dest];
          
          // 2. Translate Next Router -> Output Port
          int port = -1;
          if (next_router == -1) {
              // Direct connection (ejection)
              if (router_list[0][src].count(dest) > 0) {
                  port = router_list[0][src][dest].first;
              }
          } else {
              // Hop connection
              if (router_list[1][src].count(next_router) > 0) {
                  port = router_list[1][src][next_router].first;
              }
          }

          // 3. Save to Global Table
          // If port is still -1 here, it means the path is invalid or broken in the files
          // But we assign it anyway to prevent vector crash, TrafficManager might ignore it
          if (port != -1) {
              routing_table[src][dest] = port;
          }
      }
  }
  
  // Link the global pointer so TrafficManager can see it
  global_routing_table = &routing_table[0];
}


//11/7/2012
//basically djistra's, tested on a large dragonfly anynet configuration
void AnyNet::route(int r_start){
  int* dist = new int[_size];
  int* prev = new int[_size];
  set<int> rlist;
  for(int i = 0; i<_size; i++){
    dist[i] =  numeric_limits<int>::max();
    prev[i] = -1;
    rlist.insert(i);
  }
  dist[r_start] = 0;
  while(!rlist.empty()){
    //find min 
    int min_dist = numeric_limits<int>::max();
    int min_cand = -1;
    for(set<int>::iterator i = rlist.begin();
	i!=rlist.end();
	i++){
      if(dist[*i]<min_dist){
	min_dist = dist[*i];
	min_cand = *i;
      }
    }
    rlist.erase(min_cand);

    //neighbor
    for(map<int,pair<int,int> >::iterator i = router_list[1][min_cand].begin(); 
	i!=router_list[1][min_cand].end(); 
	i++){
      int new_dist = dist[min_cand] + i->second.second;//distance is hops not cycles
      if(new_dist < dist[i->first]){
	dist[i->first] = new_dist;
	prev[i->first] = min_cand;
      }
    }
  }
  
  //post process from the prev list
  for(int i = 0; i<_size; i++){
    if(prev[i] ==-1){ //self
      assert(i == r_start);
      for(map<int, pair<int, int> >::iterator iter = router_list[0][i].begin();
	  iter!=router_list[0][i].end();
	  iter++){
	routing_table[r_start][iter->first]=iter->second.first;
	//cout<<"node "<<iter->first<<" port "<< iter->second.first<<endl;
      }
    } else {
      int distance=0;
      int neighbor=i;
      while(prev[neighbor]!=r_start){
	assert(router_list[1][neighbor].count(prev[neighbor])>0);
	distance+=router_list[1][prev[neighbor]][neighbor].second;//REVERSE lat
	neighbor= prev[neighbor];
      }
      distance+=router_list[1][prev[neighbor]][neighbor].second;//lat

      assert( router_list[1][r_start].count(neighbor)!=0);
      int port = router_list[1][r_start][neighbor].first;
      for(map<int, pair<int,int> >::iterator iter = router_list[0][i].begin();
	  iter!=router_list[0][i].end();
	  iter++){
	routing_table[r_start][iter->first]=port;
	//cout<<"node "<<iter->first<<" port "<< port<<" dist "<<distance<<endl;
      }
    }
  }
}


void AnyNet::readFile(){

  ifstream network_list;
  string line;
  enum ParseState{HEAD_TYPE=0,
		  HEAD_ID,
		  BODY_TYPE, 
		  BODY_ID,
		  LINK_WEIGHT};
  enum ParseType{NODE=0,
		 ROUTER,
		 UNKNOWN};

  network_list.open(file_name.c_str());
  if(!network_list.is_open()){
    cout<<"Anynet:can't open network file "<<file_name<<endl;
    exit(-1);
  }
  
  //loop through the entire file
  while(!network_list.eof()){
    getline(network_list,line);
    if(line==""){
      continue;
    }

    ParseState state=HEAD_TYPE;
    //position to parse out white sspace
    int pos = 0;
    int next_pos=-1;
    string temp;
    //the first node and its type
    int head_id = -1;
    ParseType head_type = UNKNOWN;
    //stuff that head are linked to
    ParseType body_type = UNKNOWN;
    int body_id = -1;
    int link_weight = 1;

    do{

      //skip empty spaces
      next_pos = line.find(" ",pos);
      temp = line.substr(pos,next_pos-pos);
      pos = next_pos+1;
      if(temp=="" || temp==" "){
	continue;
      }

      switch(state){
      case HEAD_TYPE:
	if(temp=="router"){
	  head_type = ROUTER;
	} else if (temp == "node"){
	  head_type = NODE;
	} else {
	  cout<<"Anynet:Unknow head of line type "<<temp<<"\n";
	  assert(false);
	}
	state=HEAD_ID;
	break;
      case HEAD_ID:
	//need better error check
	head_id = atoi(temp.c_str());

	//intialize router structures
	if(router_list[NODE].count(head_id) == 0){
	  router_list[NODE][head_id] = map<int, pair<int,int> >();
	}
	if(router_list[ROUTER].count(head_id) == 0){
	  router_list[ROUTER][head_id] = map<int, pair<int,int> >();
	}  

	state=BODY_TYPE;
	break;
      case LINK_WEIGHT:
	if(temp=="router"||
	   temp == "node"){
	  //ignore
	} else {
	  link_weight= atoi(temp.c_str());
	  router_list[head_type][head_id][body_id].second=link_weight;
	  break;
	}
	//intentionally letting it flow through
      case BODY_TYPE:
	if(temp=="router"){
	  body_type = ROUTER;
	} else if (temp == "node"){
	  body_type = NODE;
	} else {
	  cout<<"Anynet:Unknow body type "<<temp<<"\n";
	  assert(false);
	}
	state=BODY_ID;
	break;
      case BODY_ID:
	body_id = atoi(temp.c_str());	
	//intialize router structures if necessary
	if(body_type==ROUTER){
	  if(router_list[NODE].count(body_id) ==0){
	    router_list[NODE][body_id] = map<int, pair<int,int> >();
	  }
	  if(router_list[ROUTER].count(body_id) == 0){
	    router_list[ROUTER][body_id] = map<int, pair<int,int> >();
	  }
	}

	if(head_type==NODE && body_type==NODE){ 

	  cout<<"Anynet:Cannot connect node to node "<<temp<<"\n";
	  assert(false);

	} else if(head_type==NODE && body_type==ROUTER){

	  if(node_list.count(head_id)!=0 &&
	     node_list[head_id]!=body_id){
	    cout<<"Anynet:Node "<<body_id<<" trying to connect to multiple router "
		<<body_id<<" and "<<node_list[head_id]<<endl;
	    assert(false);
	  }
	  node_list[head_id]=body_id;
	  router_list[NODE][body_id][head_id]=pair<int, int>(-1,1);

	} else if(head_type==ROUTER && body_type==NODE){
	  //insert and check node
	  if(node_list.count(body_id) != 0 &&
	     node_list[body_id]!=head_id){
	    cout<<"Anynet:Node "<<body_id<<" trying to connect to multiple router "
		<<body_id<<" and "<<node_list[head_id]<<endl;
	    assert(false);
	  }
	  node_list[body_id] = head_id;
	  router_list[NODE][head_id][body_id]=pair<int, int>(-1,1);

	} else if(head_type==ROUTER && body_type==ROUTER){
	  router_list[ROUTER][head_id][body_id]=pair<int, int>(-1,1);
	  if(router_list[ROUTER][body_id].count(head_id)==0){
	    router_list[ROUTER][body_id][head_id]=pair<int, int>(-1,1);
	  }
	}
	state=LINK_WEIGHT;
	break ;
      default:
	cout<<"Anynet:Unknow parse state\n";
	assert(false);
	break;
      }

    } while(pos!=0);
    if(state!=LINK_WEIGHT &&
       state!=BODY_TYPE){
      cout<<"Anynet:Incomplete parse of the line: "<<line<<endl;
    }

  }

  //map verification, make sure the information contained in both maps
  //are the same
  assert(router_list[0].size() == router_list[1].size());

  //traffic generator assumes node list is sequential and starts at 0
  vector<int> node_check;
  for(map<int,int>::iterator i = node_list.begin();
      i!=node_list.end();
      i++){
    node_check.push_back(i->first);
  }
  sort(node_check.begin(), node_check.end());
  for(size_t i = 0; i<node_check.size(); i++){
    if((size_t)node_check[i] != i){
      cout<<"Anynet:booksim trafficmanager assumes sequential node numbering starting at 0\n";
      assert(false);
    }
  }
  
}

