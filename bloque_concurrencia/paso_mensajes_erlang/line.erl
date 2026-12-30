-module(line).

-export([start/1, send/2, bounce/3, stop/1]).

start(N) when N > 0 ->
    create_node(N - 1, undefined).

send(Pid, Msg) ->
    Pid ! {send, Msg},
    ok.

bounce(Pid, Msg, Times) when Times > 0 ->
    Pid ! {bounce, Msg, Times, forward, undefined},
    ok;
bounce(_Pid, _Msg, _Times) ->
    ok.

stop(Pid) ->
    Pid ! stop,
    ok.

% Internal functions ----------------------------------------------------------

create_node(0, Next) ->
    spawn(fun() -> loop(0, Next, undefined) end);
create_node(N, Next) ->
    Pid = spawn(fun() -> loop(N, Next, undefined) end),
    create_node(N - 1, Pid).

loop(Index, Next, Prev) ->
    receive
        {send, Msg} ->
            io:format("~p received message ~p~n", [Index, Msg]),
            case Next of
                undefined -> ok;
                Pid -> Pid ! {send, Msg}
            end,
            loop(Index, Next, Prev);
        {bounce, Msg, Times, Direction, From} ->
            io:format("~p received message ~p~n", [Index, Msg]),

            NewPrev = case Direction of
                forward when From =/= undefined -> From; % guardar el PID del nodo anterior
                _ -> Prev
            end,

            NewTimes = Times - 1,
            if
                NewTimes > 0 ->
                    case {Direction, Next, NewPrev} of
                        {_, undefined, undefined} ->
                            self() ! {bounce, Msg, NewTimes, forward, undefined};
                        {forward, undefined, PrevPid} ->
                            PrevPid ! {bounce, Msg, NewTimes, backward, self()};
                        {forward, NextPid, _} ->
                            NextPid ! {bounce, Msg, NewTimes, forward, self()};
                        {backward, NextPid, undefined} ->
                            NextPid ! {bounce, Msg, NewTimes, forward, self()};
                        {backward, _, PrevPid} ->
                            PrevPid ! {bounce, Msg, NewTimes, backward, self()}
                    end;
                true ->
                    ok
            end,
            loop(Index, Next, NewPrev);
        stop ->
            io:format("~p stopping~n", [Index]),
            case Next of
                undefined -> ok;
                Pid -> Pid ! stop
            end,
            ok
    end.