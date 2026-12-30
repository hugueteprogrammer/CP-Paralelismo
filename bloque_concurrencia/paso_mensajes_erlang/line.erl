-module(line).

-export([start/1, send/2, bounce/3, stop/1]).

start(N) when N > 0 ->
    create_node(N-1, undefined).

send(Pid, Msg) ->
    Pid ! {send, Msg},
    ok.

bounce(Pid, Msg, Times) ->
    Pid ! {bounce, Msg, Times, forward, undefined},
    ok.

stop(Pid) ->
    Pid ! stop,
    ok.

% Internal functions -------------------------------------------------------------------------------------------------%

create_node(0, Next) ->
    spawn(fun() -> loop(0, Next, undefined) end);

create_node(N, Next) ->
    Pid = spawn(fun() -> loop(N, Next, undefined) end),
    create_node(N-1, Pid).

loop(Index, Next, Prev) ->
    receive
        {send, Msg} ->
            io:format("~p received message ~p~n", [Index, Msg]),
            case Next of
                undefined -> ok; %último nodo, no hay siguiente
                Pid -> Pid ! {send, Msg} %enviar al siguiente nodo
            end,
            loop(Index, Next, Prev);
        {bounce, Msg, Times, Direction, From} ->
            io:format("~p received message ~p~n", [Index, Msg]),

            NewPrev = case Direction of
                forward when From =/= undefined -> From; %si el mensaje va hacia adelante, el nodo actual se convierte en el nuevo "From" para el siguiente nodo
                _ -> Prev %si el mensaje va hacia atrás, el nodo anterior es el nuevo "From"
            end,

            NewTimes = Times - 1,
            if NewTimes > 0 ->
                case Direction of
                    forward ->
                        case Next of
                            undefined -> 
                                NewPrev ! {bounce, Msg, NewTimes, backward, self()}; %si no hay siguiente nodo, el mensaje rebota hacia atrás
                            Pid -> 
                                Pid ! {bounce, Msg, NewTimes, forward, self()}
                        end;
                    backward ->
                        case NewPrev of 
                            undefined -> 
                                Next ! {bounce, Msg, NewTimes, forward, self()}; %si no hay nodo anterior, el mensaje rebota hacia adelante
                            Pid ->
                                Pid ! {bounce, Msg, NewTimes, backward, self()}
                        end
                end,
                loop(Index, Next, NewPrev);
            true ->
                %si Times es 0 o menos, no se reenvía el mensaje
                loop(Index, Next, NewPrev)
            end;
        stop ->
            io:format("~p stopping~n", [Index]),
            if Next =/= undefined -> Next ! stop;
               true -> ok
            end,
            ok
    end.