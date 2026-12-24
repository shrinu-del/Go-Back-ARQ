network TicTocGBN
{
    submodules:
        tic: Txc1 {
            parameters:
                isSenderNode = true;
        }
        toc: Txc1 {
            parameters:
                isSenderNode = false;
        }

    connections:
        tic.out --> { delay = 500ms; } --> toc.in;
        tic.in  <-- { delay = 500ms; } <-- toc.out;
}