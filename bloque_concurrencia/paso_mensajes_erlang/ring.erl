-module(ring).

-export([start/1, send/3, stop/1, first_node/1, init_ring/3]).

start(N) ->
    spawn(?MODULE, first_node, [N]). 
    
send(Pid, N, Msg) ->
    Pid ! {msg, N, Msg},
    ok.

stop(Pid) ->
    Pid ! {stop},
    ok.

first_node(N) ->
    node_loop(spawn(?MODULE, init_ring, [N-1, self(), 2]), 1).

init_ring(N, Pid1, Cnt) ->
    case N of 
        1 -> 
            node_loop(Pid1, Cnt); 
        _ -> 
            node_loop(spawn(?MODULE, init_ring, [N-1, Pid1, Cnt+1]), Cnt)
    end. 

node_loop(Next_node, Id) ->
    receive 
        {msg, N, Msg} ->
            case N of 
                0 -> 
                    node_loop(Next_node, Id);
                _ -> 
                    io:format("~p receiving message ~p with ~p left ~n", [Id-1, Msg, N-1]),
                    Next_node ! {msg, N-1, Msg},
                    node_loop(Next_node, Id)
            end;
        {stop} -> 
            Next_node ! {stop},
            ok
    end. 
