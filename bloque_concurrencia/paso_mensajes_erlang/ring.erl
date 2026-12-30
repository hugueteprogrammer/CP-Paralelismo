-module(ring).

-export([start/1, send/3, stop/1]).

start(N) when N > 0 ->
    spawn(fun() -> first_node(N) end).

send(Pid, N, Msg) when N >= 0 ->
    Pid ! {msg, N, Msg},
    ok;
send(_Pid, _N, _Msg) ->
    ok.

stop(Pid) ->
    Pid ! stop,
    ok.

% Internal functions ----------------------------------------------------------

first_node(1) ->
    node_loop(self(), 1);
first_node(N) ->
    Self = self(),
    Next = spawn(fun() -> init_ring(N - 1, Self, 2) end),
    node_loop(Next, 1).

init_ring(1, Pid1, Cnt) ->
    node_loop(Pid1, Cnt);
init_ring(N, Pid1, Cnt) ->
    Next = spawn(fun() -> init_ring(N - 1, Pid1, Cnt + 1) end),
    node_loop(Next, Cnt).

node_loop(NextNode, Id) ->
    receive
        {msg, N, Msg} when N > 0 ->
            io:format("~p receiving message ~p with ~p left~n", [Id - 1, Msg, N - 1]),
            NextNode ! {msg, N - 1, Msg},
            node_loop(NextNode, Id);
        {msg, _N, _Msg} ->
            node_loop(NextNode, Id);
        stop ->
            NextNode ! stop,
            ok
    end.